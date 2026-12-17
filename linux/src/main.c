/* unigtw: Linux gateway for Mobilus COSMO blinds and Bresser 7-in-1. */
#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/random.h>
#include <time.h>
#include <unistd.h>

#include "bresser.h"
#include "config.h"
#include "cosmo/cosmo.h"
#include "ctl.h"
#include "gateway.h"
#include "log.h"
#include "radio.h"
#include "state.h"

#ifndef UNIGTW_VERSION
#define UNIGTW_VERSION "0.0.0-dev"
#endif

#define DEFAULT_CONFIG "/etc/unigtw/config.toml"

static void usage(FILE *f) {
  fprintf(
      f,
      "usage: unigtw [--config PATH] [--verbose] <command> [args]\n"
      "\n"
      "commands:\n"
      "  run                       run the gateway (radios + MQTT)\n"
      "  check-config              validate the config file and exit\n"
      "  probe                     check every configured CC1101 answers\n"
      "  sniff [cosmo|bresser]     print received packets (gateway "
      "stopped)\n"
      "  scan cosmo|bresser [--span kHz] [--step kHz] [--dwell s]\n"
      "                            RSSI sweep around the profile frequency to "
      "find\n"
      "                            freq_offset_khz (radio not used by the "
      "gateway)\n"
      "  status                    ask the running gateway for status\n"
      "  send <channel> up|down|stop|query|position <0-100>\n"
      "  pair <channel> stop_up|prog [--yes]   pairing (prog asks to confirm)\n"
      "  new-serial                print an unused random channel serial\n"
      "  state-restore <backup> [--counter-jump N]   restore state file\n"
      "  version                   print the version\n"
      "\n"
      "default config: %s\n",
      DEFAULT_CONFIG);
}

static int load_config(const char *path, config_t *cfg, bool need_password) {
  char err[512];
  if (config_load_file(path, cfg, err, sizeof(err))) {
    fprintf(stderr, "config: %s\n", err);
    return -1;
  }
  if (need_password && config_load_password(cfg, err, sizeof(err))) {
    fprintf(stderr, "config: %s\n", err);
    return -1;
  }
  log_level_t lvl;
  if (log_parse_level(cfg->log_level, &lvl) == 0)
    log_set_level(lvl);
  return 0;
}

/* ── sniff ───────────────────────────────────────────────────────────────── */

static volatile sig_atomic_t s_stop;
static void on_sig(int s) {
  (void)s;
  s_stop = 1;
}

static void print_ts(void) {
  struct timespec ts;
  struct tm tm;
  clock_gettime(CLOCK_REALTIME, &ts);
  localtime_r(&ts.tv_sec, &tm);
  printf("%02d:%02d:%02d.%03ld ", tm.tm_hour, tm.tm_min, tm.tm_sec,
         ts.tv_nsec / 1000000);
}

static void print_hex(const uint8_t *b, unsigned n) {
  for (unsigned i = 0; i < n; i++)
    printf("%02x", b[i]);
}

static void sniff_bresser(radio_t *r) {
  uint8_t buf[64];
  int8_t rssi;
  int16_t foff;
  if (gpio_edge_read(r->edge) <= 0 ||
      cc1101_read_packet(&r->dev, buf, &rssi, &foff))
    return;
  bresser_t b;
  bresser_status_t st = bresser_decode_packet(buf, r->dev.pkt_len, &b);
  print_ts();
  printf("bresser rssi=%d foff=%+d raw=", rssi, foff);
  print_hex(buf, r->dev.pkt_len);
  if (st == BRESSER_OK) {
    printf(" %d-in-1 id=0x%04X type=%d", b.protocol, (unsigned)b.id,
           b.sensor_type);
    if (b.has_temp)
      printf(" temp=%.1fC hum=%d%%", b.temperature_c, b.humidity);
    if (b.has_wind)
      printf(" wind=%.1f/%.1fm/s dir=%d", b.wind_avg_ms, b.wind_gust_ms,
             b.wind_dir_deg);
    if (b.has_rain)
      printf(" rain=%.1fmm", b.rain_mm);
    if (b.has_light)
      printf(" light=%.0flx", b.light_lux);
    if (b.has_uv)
      printf(" uv=%.1f", b.uv_index);
    if (b.has_battery)
      printf(" bat=%s", b.battery_ok ? "ok" : "low");
    printf("\n");
  } else {
    printf(" (decode error %d)\n", st);
  }
  fflush(stdout);
}

static void sniff_cosmo(radio_t *r) {
  cosmo_raw_packet_t raw;
  int16_t foff;
  if (gpio_edge_read(r->edge) <= 0 ||
      cc1101_read_packet(&r->dev, raw.data, &raw.rssi, &foff))
    return;
  cosmo_packet_t pkt;
  print_ts();
  printf("cosmo rssi=%d foff=%+d raw=", raw.rssi, foff);
  print_hex(raw.data, COSMO_RAW_PACKET_LEN);
  if (cosmo_decode(&raw, &pkt) == ESP_OK) {
    char s[160];
    cosmo_packet_to_str(&pkt, s, sizeof(s));
    printf(" %s\n", s);
  } else {
    printf(" (undecodable)\n");
  }
  fflush(stdout);
}

static int cmd_sniff(const config_t *cfg, const char *which) {
  static radio_t radios[2];
  int ep = epoll_create1(EPOLL_CLOEXEC);
  int opened = 0;
  for (int i = 0; i < cfg->n_radios; i++) {
    const radio_cfg_t *rc = &cfg->radios[i];
    if (which &&
        strcmp(which, rc->profile == PROFILE_COSMO ? "cosmo" : "bresser"))
      continue;
    if (radio_open(&radios[i], rc)) {
      fprintf(stderr, "cannot open radio '%s' (is the gateway running?)\n",
              rc->name);
      continue;
    }
    struct epoll_event ev = {.events = EPOLLIN, .data.u32 = (uint32_t)i};
    epoll_ctl(ep, EPOLL_CTL_ADD, radio_fd(&radios[i]), &ev);
    opened++;
  }
  if (!opened) {
    fprintf(stderr, "no radio to sniff\n");
    close(ep);
    return 1;
  }
  signal(SIGINT, on_sig);
  signal(SIGTERM, on_sig);
  fprintf(stderr, "sniffing, Ctrl-C to stop\n");
  while (!s_stop) {
    struct epoll_event evs[2];
    int n = epoll_wait(ep, evs, 2, 1000);
    for (int i = 0; i < n; i++) {
      radio_t *r = &radios[evs[i].data.u32];
      if (r->cfg->profile == PROFILE_COSMO)
        sniff_cosmo(r);
      else
        sniff_bresser(r);
    }
  }
  for (int i = 0; i < cfg->n_radios; i++)
    if (radios[i].open)
      radio_close(&radios[i]);
  close(ep);
  return 0;
}

static int cmd_probe(const config_t *cfg) {
  int rc = 0;
  for (int i = 0; i < cfg->n_radios; i++) {
    const radio_cfg_t *r = &cfg->radios[i];
    spidev_t spi = {.fd = -1};
    cc1101_bus_t bus;
    cc1101_t dev;
    if (spidev_open(&spi, r->spi_device, r->spi_speed_hz)) {
      rc = 1;
      continue;
    }
    spidev_bus(&spi, &bus);
    if (cc1101_probe(&dev, &bus)) {
      printf("%-8s %s: no CC1101 found\n", r->name, r->spi_device);
      rc = 1;
    } else {
      printf("%-8s %s: CC1101 PARTNUM=0x%02X VERSION=0x%02X\n", r->name,
             r->spi_device, dev.partnum, dev.version);
    }
    spidev_close(&spi);
  }
  return rc;
}

/* ── scan ────────────────────────────────────────────────────────────────── */

static int parse_num(const char *s, double lo, double hi, double *out) {
  char *end;
  double v = strtod(s, &end);
  if (*s == '\0' || *end != '\0' || v < lo || v > hi)
    return -1;
  *out = v;
  return 0;
}

#define SCAN_MAX_BINS 81

static int cmd_scan(const config_t *cfg, int nargs, char **args) {
  if (nargs < 1 || (nargs % 2) != 1) {
    usage(stderr);
    return 2;
  }
  double span = 300, step = 25, dwell = 13;
  for (int i = 1; i + 1 < nargs; i += 2) {
    double *dst = strcmp(args[i], "--span") ? NULL : &span;
    double lo = 10, hi = 1000;
    if (!strcmp(args[i], "--step")) {
      dst = &step;
      lo = 5;
      hi = 200;
    } else if (!strcmp(args[i], "--dwell")) {
      dst = &dwell;
      lo = 0.5;
      hi = 120;
    }
    if (!dst || parse_num(args[i + 1], lo, hi, dst)) {
      fprintf(stderr, "scan: bad option %s %s\n", args[i], args[i + 1]);
      return 2;
    }
  }
  int n = (int)(2 * span / step) + 1;
  if (n > SCAN_MAX_BINS) {
    fprintf(stderr, "scan: too many steps (%d > %d): widen --step\n", n,
            SCAN_MAX_BINS);
    return 2;
  }
  const radio_cfg_t *rc = NULL;
  for (int i = 0; i < cfg->n_radios; i++)
    if (!strcmp(args[0],
                cfg->radios[i].profile == PROFILE_COSMO ? "cosmo" : "bresser"))
      rc = &cfg->radios[i];
  if (!rc) {
    fprintf(stderr, "scan: no '%s' radio in the config\n", args[0]);
    return 1;
  }
  static radio_t r;
  if (radio_open(&r, rc)) {
    fprintf(stderr, "cannot open radio '%s' (is the gateway running?)\n",
            rc->name);
    return 1;
  }
  signal(SIGINT, on_sig);
  signal(SIGTERM, on_sig);
  double base = cc1101_profile_freq_mhz(rc->profile);
  fprintf(stderr,
          "scanning %.3f..%.3f MHz in %.0f kHz steps, %.1f s each (profile "
          "%.4f MHz, configured freq_offset_khz %+.0f); Ctrl-C to stop\n",
          base - span / 1000, base + span / 1000, step, dwell, base,
          rc->freq_offset_khz);
  if (rc->profile == PROFILE_COSMO)
    fprintf(stderr, "press a Mobilus remote button every second or two "
                    "during the whole scan\n");
  double f[SCAN_MAX_BINS], mx[SCAN_MAX_BINS], med[SCAN_MAX_BINS];
  int done = 0;
  for (; done < n && !s_stop; done++) {
    f[done] = base + (-span + done * step) / 1000.0;
    if (cc1101_scan_tune(&r.dev, f[done])) {
      fprintf(stderr, "scan: SPI error\n");
      break;
    }
    unsigned hist[141] = {0}, total = 0;
    int best = -140;
    struct timespec t0, now, nap = {0, 2000000};
    clock_gettime(CLOCK_MONOTONIC, &t0);
    do {
      uint8_t raw;
      if (cc1101_read_status(&r.dev, CC1101_RSSI, &raw) == 0) {
        int v = cc1101_rssi_dbm(raw);
        v = v < -140 ? -140 : v > 0 ? 0 : v;
        hist[v + 140]++;
        total++;
        if (v > best)
          best = v;
      }
      nanosleep(&nap, NULL);
      clock_gettime(CLOCK_MONOTONIC, &now);
    } while (!s_stop &&
             (now.tv_sec - t0.tv_sec) + (now.tv_nsec - t0.tv_nsec) / 1e9 <
                 dwell);
    unsigned acc = 0;
    int m = -140;
    for (int k = 0; k <= 140; k++) {
      acc += hist[k];
      if (acc * 2 >= total) {
        m = k - 140;
        break;
      }
    }
    mx[done] = best;
    med[done] = m;
    printf("%.3f MHz  max %4d dBm  median %4d dBm  ", f[done], best, m);
    for (int k = -110; k < best; k += 1)
      putchar('#');
    putchar('\n');
    fflush(stdout);
  }
  radio_close(&r);
  if (done < 3)
    return 1;
  double floor_dbm = med[0];
  for (int i = 1; i < done; i++)
    if (med[i] < floor_dbm)
      floor_dbm = med[i];
  double peak = cc1101_scan_peak_mhz(f, mx, done);
  double top = mx[0];
  for (int i = 1; i < done; i++)
    if (mx[i] > top)
      top = mx[i];
  printf("strongest signal ~%.3f MHz, %.0f dB above the floor (%.0f dBm)\n",
         peak, top - floor_dbm, floor_dbm);
  if (top - floor_dbm < 6) {
    printf("no clear signal: make the transmitter send during the scan and "
           "try again (longer --dwell)\n");
    return 1;
  }
  printf("suggested freq_offset_khz = %.0f\n", (peak - base) * 1000.0);
  return 0;
}

/* ── control-socket clients ──────────────────────────────────────────────── */

/* PROG adds/removes the gateway on the motor (see docs): confirm first. */
static bool confirm_prog(int argc, char **argv) {
  bool yes = false, prog = false;
  for (int i = 0; i < argc; i++) {
    yes |= strcmp(argv[i], "--yes") == 0;
    prog |= strcmp(argv[i], "prog") == 0;
  }
  if (strcmp(argv[0], "pair") != 0 || !prog || yes)
    return true;
  fprintf(stderr, "PROG changes the motor's paired remotes. Type 'yes' to "
                  "send it: ");
  char buf[16] = "";
  if (!fgets(buf, sizeof(buf), stdin))
    return false;
  return strcmp(buf, "yes\n") == 0 || strcmp(buf, "yes") == 0;
}

static int cmd_ctl(const config_t *cfg, int argc, char **argv) {
  char line[CTL_MAX_LINE] = "";
  if (!confirm_prog(argc, argv)) {
    fprintf(stderr, "aborted\n");
    return 1;
  }
  for (int i = 0; i < argc; i++) {
    if (strcmp(argv[i], "--yes") == 0)
      continue;
    if (strlen(line) + strlen(argv[i]) + 2 >= sizeof(line)) {
      fprintf(stderr, "request too long\n");
      return 2;
    }
    if (line[0])
      strcat(line, " ");
    strcat(line, argv[i]);
  }
  char reply[4096];
  int rc = ctl_request(cfg->control_socket, line, reply, sizeof(reply));
  if (rc < 0) {
    fprintf(stderr, "gateway not running (no answer on %s)\n",
            cfg->control_socket);
    return 1;
  }
  fputs(reply, rc == 0 ? stdout : stderr);
  return rc == 0 ? 0 : 1;
}

/* ── new-serial ──────────────────────────────────────────────────────────── */

static int cmd_new_serial(const config_t *cfg) {
  for (int tries = 0; tries < 100; tries++) {
    uint32_t r;
    if (getrandom(&r, sizeof(r), 0) != sizeof(r)) {
      perror("getrandom");
      return 1;
    }
    uint32_t serial = r & 0x001FFFE0u; /* 21 bits, low 5 bits clear */
    if (serial == 0)
      continue;
    bool used = false;
    for (int i = 0; i < cfg->n_channels && !used; i++) {
      used = cfg->channels[i].serial == serial;
      for (int j = 0; j < cfg->channels[i].n_remotes; j++)
        used |= cfg->channels[i].remotes[j] == serial;
    }
    if (!used) {
      printf("0x%08X\n", serial);
      return 0;
    }
  }
  return 1;
}

static int cmd_state_restore(const config_t *cfg, int argc, char **argv) {
  unsigned jump = 1000;
  const char *backup = NULL;
  for (int i = 0; i < argc; i++) {
    if (strcmp(argv[i], "--counter-jump") == 0 && i + 1 < argc)
      jump = (unsigned)strtoul(argv[++i], NULL, 10);
    else if (!backup)
      backup = argv[i];
    else {
      usage(stderr);
      return 2;
    }
  }
  if (!backup) {
    usage(stderr);
    return 2;
  }
  char reply[64];
  if (ctl_request(cfg->control_socket, "status", reply, sizeof(reply)) >= 0) {
    fprintf(stderr, "stop the gateway before restoring state\n");
    return 1;
  }
  char err[512];
  if (state_restore(backup, cfg->state_file, jump, err, sizeof(err))) {
    fprintf(stderr, "%s\n", err);
    return 1;
  }
  printf("restored %s to %s, counters +%u\n", backup, cfg->state_file, jump);
  return 0;
}

int main(int argc, char **argv) {
  const char *config_path = getenv("UNIGTW_CONFIG");
  bool verbose = false;
  static const struct option opts[] = {{"config", required_argument, 0, 'c'},
                                       {"verbose", no_argument, 0, 'v'},
                                       {"version", no_argument, 0, 'V'},
                                       {"help", no_argument, 0, 'h'},
                                       {0, 0, 0, 0}};
  int o;
  while ((o = getopt_long(argc, argv, "+c:vVh", opts, NULL)) != -1) {
    switch (o) {
    case 'c':
      config_path = optarg;
      break;
    case 'v':
      verbose = true;
      break;
    case 'V':
      printf("unigtw %s\n", UNIGTW_VERSION);
      return 0;
    case 'h':
      usage(stdout);
      return 0;
    default:
      usage(stderr);
      return 2;
    }
  }
  if (optind >= argc) {
    usage(stderr);
    return 2;
  }
  const char *cmd = argv[optind];
  int nargs = argc - optind - 1;
  char **args = argv + optind + 1;
  if (strcmp(cmd, "version") == 0) {
    printf("unigtw %s\n", UNIGTW_VERSION);
    return 0;
  }
  if (!config_path)
    config_path = DEFAULT_CONFIG;
  static config_t cfg;
  bool run = strcmp(cmd, "run") == 0;
  if (load_config(config_path, &cfg, run))
    return 1;
  if (verbose)
    log_set_level(LOG_DEBUG);

  if (run && nargs == 0)
    return gateway_run(&cfg, UNIGTW_VERSION);
  if (strcmp(cmd, "check-config") == 0 && nargs == 0) {
    printf("%s: ok (%d radio(s), %d channel(s), %d weather ID(s))\n",
           config_path, cfg.n_radios, cfg.n_channels, cfg.bresser.n_ids);
    return 0;
  }
  if (strcmp(cmd, "probe") == 0 && nargs == 0)
    return cmd_probe(&cfg);
  if (strcmp(cmd, "scan") == 0)
    return cmd_scan(&cfg, nargs, args);
  if (strcmp(cmd, "sniff") == 0 && nargs <= 1)
    return cmd_sniff(&cfg, nargs ? args[0] : NULL);
  if ((strcmp(cmd, "send") == 0 || strcmp(cmd, "pair") == 0 ||
       strcmp(cmd, "status") == 0))
    return cmd_ctl(&cfg, nargs + 1, argv + optind);
  if (strcmp(cmd, "new-serial") == 0 && nargs == 0)
    return cmd_new_serial(&cfg);
  if (strcmp(cmd, "state-restore") == 0)
    return cmd_state_restore(&cfg, nargs, args);
  usage(stderr);
  return 2;
}

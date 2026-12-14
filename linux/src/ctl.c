#include "ctl.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

#include "log.h"

static int make_addr(const char *path, struct sockaddr_un *a) {
  memset(a, 0, sizeof(*a));
  a->sun_family = AF_UNIX;
  if (strlen(path) >= sizeof(a->sun_path))
    return -1;
  strcpy(a->sun_path, path);
  return 0;
}

int ctl_listen(const char *path) {
  struct sockaddr_un a;
  if (make_addr(path, &a)) {
    LOGE("control socket path too long: %s", path);
    return -1;
  }
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
  if (fd < 0)
    return -1;
  unlink(path);
  mode_t old = umask(0077); /* owner only: pairing must not be open to all */
  int rc = bind(fd, (struct sockaddr *)&a, sizeof(a));
  umask(old);
  if (rc < 0 || listen(fd, 4) < 0) {
    LOGE("control socket %s: %s", path, strerror(errno));
    close(fd);
    return -1;
  }
  return fd;
}

static void set_timeout(int fd, int sec) {
  struct timeval tv = {sec, 0};
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

int ctl_request(const char *path, const char *line, char *buf, size_t n) {
  struct sockaddr_un a;
  if (make_addr(path, &a))
    return -1;
  int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
  if (fd < 0)
    return -1;
  if (connect(fd, (struct sockaddr *)&a, sizeof(a)) < 0) {
    close(fd);
    return -1;
  }
  set_timeout(fd, 10);
  dprintf(fd, "%s\n", line);
  size_t got = 0;
  ssize_t r;
  while (got + 1 < n && (r = read(fd, buf + got, n - 1 - got)) > 0)
    got += (size_t)r;
  buf[got] = '\0';
  close(fd);
  if (strncmp(buf, "ok", 2) == 0)
    return 0;
  return got ? 1 : -1;
}

int ctl_read_request(int fd, char *line, size_t n) {
  set_timeout(fd, 1);
  size_t got = 0;
  while (got + 1 < n) {
    ssize_t r = read(fd, line + got, 1);
    if (r <= 0)
      return -1;
    if (line[got] == '\n')
      break;
    got++;
  }
  line[got] = '\0';
  return 0;
}

void ctl_reply(int fd, const char *fmt, ...) {
  char buf[4096];
  va_list ap;
  va_start(ap, fmt);
  int len = vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  if (len > 0) {
    ssize_t w = write(
        fd, buf, (size_t)len < sizeof(buf) ? (size_t)len : sizeof(buf) - 1);
    (void)w;
  }
}

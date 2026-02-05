#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

static void die_perror(const char *msg) {
  perror(msg);
  exit(1);
}

static uint16_t parse_port(const char *s) {
  char *end = NULL;
  errno = 0;
  long v = strtol(s, &end, 10);
  if (errno != 0 || end == s || *end != '\0' || v < 1 || v > 65535) {
    fprintf(stderr, "Invalid port: %s\n", s);
    exit(2);
  }
  return (uint16_t)v;
}

static long parse_long(const char *s) {
  char *end = NULL;
  errno = 0;
  long v = strtol(s, &end, 10);
  if (errno != 0 || end == s || *end != '\0') {
    fprintf(stderr, "Invalid integer: %s\n", s);
    exit(2);
  }
  return v;
}

static ssize_t recv_line(int fd, char *buf, size_t cap) {
  size_t n = 0;
  while (n + 1 < cap) {
    char c;
    ssize_t r = recv(fd, &c, 1, 0);
    if (r == 0) break;
    if (r < 0) return -1;
    if (c == '\r') continue;
    buf[n++] = c;
    if (c == '\n') break;
  }
  buf[n] = '\0';
  return (ssize_t)n;
}

int main(int argc, char **argv) {
  if (argc != 4) {
    fprintf(stderr, "Usage: %s <server_ip> <port> <integer>\n", argv[0]);
    return 2;
  }

  const char *ip = argv[1];
  uint16_t port = parse_port(argv[2]);
  long val = parse_long(argv[3]);

  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) die_perror("socket");

  struct sockaddr_in sa;
  memset(&sa, 0, sizeof(sa));
  sa.sin_family = AF_INET;
  sa.sin_port = htons(port);
  if (inet_pton(AF_INET, ip, &sa.sin_addr) != 1) {
    fprintf(stderr, "Invalid IP address: %s\n", ip);
    close(fd);
    return 2;
  }

  if (connect(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) die_perror("connect");

  char msg[64];
  int len = snprintf(msg, sizeof(msg), "%ld\n", val);
  if (len < 0) {
    close(fd);
    return 1;
  }

  if (send(fd, msg, (size_t)len, 0) < 0) die_perror("send");

  char line[256];
  ssize_t n = recv_line(fd, line, sizeof(line));
  if (n < 0) die_perror("recv");

  if (n == 0) {
    fprintf(stderr, "Server closed without response\n");
    close(fd);
    return 1;
  }

  printf("%s", line);
  close(fd);
  return 0;
}


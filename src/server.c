#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>

#define BACKLOG 64
#define LINE_MAX 256

typedef struct ClientCtx {
  int fd;
  struct sockaddr_in addr;
} ClientCtx;

static volatile sig_atomic_t g_stop = 0;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_active_clients = 0;
static unsigned long g_total_requests = 0;

static void on_sigint(int signo) {
  (void)signo;
  g_stop = 1;
}

static void die_perror(const char *msg) {
  perror(msg);
  exit(1);
}

static int create_listen_socket(uint16_t port) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) die_perror("socket");

  int yes = 1;
  if (setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)) < 0) {
    die_perror("setsockopt(SO_REUSEADDR)");
  }

  struct sockaddr_in sa;
  memset(&sa, 0, sizeof(sa));
  sa.sin_family = AF_INET;
  sa.sin_addr.s_addr = htonl(INADDR_ANY);
  sa.sin_port = htons(port);

  if (bind(fd, (struct sockaddr *)&sa, sizeof(sa)) < 0) die_perror("bind");
  if (listen(fd, BACKLOG) < 0) die_perror("listen");

  return fd;
}

static ssize_t recv_line(int fd, char *buf, size_t cap) {
  // Read until '\n' (or buffer full). Returns bytes in buf (NUL-terminated).
  size_t n = 0;
  while (n + 1 < cap) {
    char c;
    ssize_t r = recv(fd, &c, 1, 0);
    if (r == 0) break;          // peer closed
    if (r < 0) return -1;       // errno set by recv
    if (c == '\r') continue;    // ignore CR
    buf[n++] = c;
    if (c == '\n') break;
  }
  buf[n] = '\0';
  return (ssize_t)n;
}

static void *client_thread(void *arg) {
  ClientCtx *ctx = (ClientCtx *)arg;

  char ip[INET_ADDRSTRLEN] = {0};
  inet_ntop(AF_INET, &ctx->addr.sin_addr, ip, sizeof(ip));
  uint16_t port = ntohs(ctx->addr.sin_port);

  pthread_mutex_lock(&g_lock);
  g_active_clients++;
  int active_now = g_active_clients;
  pthread_mutex_unlock(&g_lock);

  printf("[+] client %s:%u connected (active=%d)\n", ip, port, active_now);

  char line[LINE_MAX];
  ssize_t n = recv_line(ctx->fd, line, sizeof(line));
  if (n < 0) {
    perror("recv");
    goto done;
  }
  if (n == 0) {
    printf("[-] client %s:%u closed without data\n", ip, port);
    goto done;
  }

  // Parse integer from line
  char *end = NULL;
  errno = 0;
  long val = strtol(line, &end, 10);
  if (errno != 0 || end == line) {
    const char *err = "ERR expected integer line\n";
    (void)send(ctx->fd, err, strlen(err), 0);
    goto done;
  }

  long out = val - 1;
  char resp[64];
  int len = snprintf(resp, sizeof(resp), "%ld\n", out);
  if (len < 0) goto done;

  pthread_mutex_lock(&g_lock);
  g_total_requests++;
  unsigned long total = g_total_requests;
  pthread_mutex_unlock(&g_lock);

  (void)send(ctx->fd, resp, (size_t)len, 0);
  printf("[=] client %s:%u %ld -> %ld (total_requests=%lu)\n", ip, port, val,
         out, total);

done:
  close(ctx->fd);
  free(ctx);

  pthread_mutex_lock(&g_lock);
  g_active_clients--;
  active_now = g_active_clients;
  pthread_mutex_unlock(&g_lock);

  printf("[-] client %s:%u disconnected (active=%d)\n", ip, port, active_now);
  return NULL;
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

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Usage: %s <port>\n", argv[0]);
    return 2;
  }

  struct sigaction sa;
  memset(&sa, 0, sizeof(sa));
  sa.sa_handler = on_sigint;
  sigemptyset(&sa.sa_mask);
  if (sigaction(SIGINT, &sa, NULL) < 0) die_perror("sigaction(SIGINT)");

  uint16_t port = parse_port(argv[1]);
  int listen_fd = create_listen_socket(port);
  printf("[*] listening on 0.0.0.0:%u (Ctrl+C to stop)\n", port);

  while (!g_stop) {
    struct sockaddr_in client_addr;
    socklen_t addrlen = (socklen_t)sizeof(client_addr);
    int cfd = accept(listen_fd, (struct sockaddr *)&client_addr, &addrlen);
    if (cfd < 0) {
      if (errno == EINTR) continue; // interrupted by signal
      perror("accept");
      continue;
    }

    ClientCtx *ctx = (ClientCtx *)calloc(1, sizeof(ClientCtx));
    if (!ctx) {
      fprintf(stderr, "OOM\n");
      close(cfd);
      continue;
    }
    ctx->fd = cfd;
    ctx->addr = client_addr;

    pthread_t tid;
    int rc = pthread_create(&tid, NULL, client_thread, ctx);
    if (rc != 0) {
      fprintf(stderr, "pthread_create: %s\n", strerror(rc));
      close(cfd);
      free(ctx);
      continue;
    }
    pthread_detach(tid);
  }

  printf("[*] shutting down...\n");
  close(listen_fd);
  return 0;
}


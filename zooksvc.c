#include "http.h"
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>

static char *fix_rce_saved = NULL;
static char *fix_socket_saved = NULL;
static char *fix_aliasing_saved = NULL;
static char *blockchain_saved = NULL;

static void process_client(int fd)
{
    if (fix_rce_saved) setenv("ZOOBAR_FIX_RCE", fix_rce_saved, 1);
    if (fix_socket_saved) setenv("ZOOBAR_FIX_SOCKET", fix_socket_saved, 1);
    if (fix_aliasing_saved) setenv("ZOOBAR_FIX_ALIASING", fix_aliasing_saved, 1);
    if (blockchain_saved) setenv("ZOOBAR_BLOCKCHAIN", blockchain_saved, 1);

    static char env[8192];
    static size_t env_len = 8192;
    char reqpath[4096];
    const char *errmsg;

    if ((errmsg = http_request_line(fd, reqpath, env, &env_len))) {
        http_err(fd, 500, "http_request_line: %s", errmsg);
        return;
    }

    env_deserialize(env, sizeof(env));

    if ((errmsg = http_request_headers(fd))) {
        http_err(fd, 500, "http_request_headers: %s", errmsg);
    } else {
        http_serve(fd, getenv("REQUEST_URI"));
    }

    clearenv();
}

int main(int argc, char **argv)
{
    char *v;
    if ((v = getenv("ZOOBAR_FIX_RCE"))) fix_rce_saved = strdup(v);
    if ((v = getenv("ZOOBAR_FIX_SOCKET"))) fix_socket_saved = strdup(v);
    if ((v = getenv("ZOOBAR_FIX_ALIASING"))) fix_aliasing_saved = strdup(v);
    if ((v = getenv("ZOOBAR_BLOCKCHAIN"))) blockchain_saved = strdup(v);
    int http_fd, rpc_fd;
    char buf[256];
    int client_fd;
    ssize_t n;

    if (argc != 3)
        errx(1, "Usage: %s <http_fd> <rpc_fd>", argv[0]);

    http_fd = atoi(argv[1]);
    rpc_fd = atoi(argv[2]);

    fprintf(stderr, "zooksvc: Started with http_fd=%d, rpc_fd=%d\n", http_fd, rpc_fd);

    for (;;) {
        n = recvfd(http_fd, buf, sizeof(buf), &client_fd);

        if (n < 0) {
            warn("recvfd");
            continue;
        }

        if (n == 0) {
            fprintf(stderr, "zooksvc: Connection closed by zookd\n");
            break;
        }

        fprintf(stderr, "zooksvc: Received client fd=%d\n", client_fd);

        process_client(client_fd);

        close(client_fd);
    }

    close(http_fd);
    close(rpc_fd);

    return 0;
}

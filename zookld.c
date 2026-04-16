#include "http.h"
#include <err.h>
#include <pwd.h>
#include <grp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>

struct service {
    const char *name;
    const char *binary;
    const char **argv;
    uid_t uid;
    gid_t gid;
    const char *chroot_dir;
    int http_fd;
    int rpc_fd;
    pid_t pid;
    int broken;
};

#define MAX_SERVICES 10
static struct service services[MAX_SERVICES];
static int num_services = 0;

static void sigchld_handler(int sig)
{
    int status;
    pid_t pid;

    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        for (int i = 0; i < num_services; i++) {
            if (services[i].pid == pid) {
                if (WIFSIGNALED(status)) {
                    fprintf(stderr, "Service %s (PID %d) terminated by signal %d\n",
                            services[i].name, pid, WTERMSIG(status));
                    services[i].broken = 1;

                    fprintf(stderr, "Restarting service %s...\n", services[i].name);
                } else if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
                    fprintf(stderr, "Service %s (PID %d) exited with status %d\n",
                            services[i].name, pid, WEXITSTATUS(status));
                    services[i].broken = 1;
                }
                services[i].pid = 0;
                break;
            }
        }
    }
}

static int launch_service(struct service *svc)
{
    int http_sv[2], rpc_sv[2];
    pid_t pid;

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, http_sv) < 0) {
        warn("socketpair http");
        return -1;
    }
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, rpc_sv) < 0) {
        warn("socketpair rpc");
        close(http_sv[0]);
        close(http_sv[1]);
        return -1;
    }

    pid = fork();
    if (pid < 0) {
        warn("fork");
        close(http_sv[0]);
        close(http_sv[1]);
        close(rpc_sv[0]);
        close(rpc_sv[1]);
        return -1;
    }

    if (pid == 0) {

        close(http_sv[0]);
        close(rpc_sv[0]);

        if (svc->gid != 0) {
            if (setgroups(1, &svc->gid) < 0)
                err(1, "setgroups");
            if (setresgid(svc->gid, svc->gid, svc->gid) < 0)
                err(1, "setresgid");
        }

        if (svc->chroot_dir) {
            if (chdir(svc->chroot_dir) < 0)
                err(1, "chdir %s", svc->chroot_dir);
            if (chroot(svc->chroot_dir) < 0)
                err(1, "chroot %s", svc->chroot_dir);
        }

        if (svc->uid != 0) {
            if (setresuid(svc->uid, svc->uid, svc->uid) < 0)
                err(1, "setresuid");
        }

        char http_fd_str[32], rpc_fd_str[32];
        snprintf(http_fd_str, sizeof(http_fd_str), "%d", http_sv[1]);
        snprintf(rpc_fd_str, sizeof(rpc_fd_str), "%d", rpc_sv[1]);

        const char *argv[10];
        int argc = 0;
        argv[argc++] = svc->binary;
        argv[argc++] = http_fd_str;
        argv[argc++] = rpc_fd_str;

        if (svc->argv) {
            for (int i = 0; svc->argv[i] && argc < 9; i++) {
                argv[argc++] = svc->argv[i];
            }
        }
        argv[argc] = NULL;

        execv(svc->binary, (char **)argv);
        err(1, "execv %s", svc->binary);
    }

    close(http_sv[1]);
    close(rpc_sv[1]);

    svc->http_fd = http_sv[0];
    svc->rpc_fd = rpc_sv[0];
    svc->pid = pid;
    svc->broken = 0;

    fprintf(stderr, "Launched service %s (PID %d, UID %d, GID %d)\n",
            svc->name, pid, svc->uid, svc->gid);

    return 0;
}

static void add_service(const char *name, const char *binary, const char **argv,
                       uid_t uid, gid_t gid, const char *chroot_dir)
{
    if (num_services >= MAX_SERVICES)
        errx(1, "Too many services");

    services[num_services].name = name;
    services[num_services].binary = binary;
    services[num_services].argv = argv;
    services[num_services].uid = uid;
    services[num_services].gid = gid;
    services[num_services].chroot_dir = chroot_dir;
    services[num_services].http_fd = -1;
    services[num_services].rpc_fd = -1;
    services[num_services].pid = 0;
    services[num_services].broken = 0;

    num_services++;
}

int main(int argc, char **argv)
{
    if (argc != 2)
        errx(1, "Usage: %s <port>", argv[0]);

    if (getuid() != 0)
        errx(1, "zookld must run as root");

    const char *port = argv[1];
    int svc_sock[2];  
    pid_t zookd_pid, zooksvc_pid, authsvc_pid;

    if (socketpair(AF_UNIX, SOCK_STREAM, 0, svc_sock) < 0)
        err(1, "socketpair");

    /* Launch zooksvc first */
    zooksvc_pid = fork();
    if (zooksvc_pid < 0)
        err(1, "fork zooksvc");

    if (zooksvc_pid == 0) {
        /* Child: zooksvc */
        close(svc_sock[0]);  /* Close zookd's end */

        /* Set UID/GID for zooksvc (1002) */
        uid_t svc_uid = 1002, svc_gid = 11111;
        if (setgroups(1, &svc_gid) < 0)
            err(1, "setgroups");
        if (setresgid(svc_gid, svc_gid, svc_gid) < 0)
            err(1, "setresgid");
        if (setresuid(svc_uid, svc_uid, svc_uid) < 0)
            err(1, "setresuid");

        /* Execute zooksvc with socket FD as argument */
        char fd_str[32];
        snprintf(fd_str, sizeof(fd_str), "%d", svc_sock[1]);
        extern char **environ;
        execle("./zooksvc", "zooksvc", fd_str, "0", NULL, environ);
        err(1, "execle zooksvc");
    }

    /* Launch zookd */
    zookd_pid = fork();
    if (zookd_pid < 0)
        err(1, "fork zookd");

    if (zookd_pid == 0) {
        /* Child: zookd */
        close(svc_sock[1]);  /* Close zooksvc's end */

        /* Set UID/GID for zookd (1001) */
        uid_t zookd_uid = 1001, zookd_gid = 1001;
        if (setgroups(1, &zookd_gid) < 0)
            err(1, "setgroups");
        if (setresgid(zookd_gid, zookd_gid, zookd_gid) < 0)
            err(1, "setresgid");
        if (setresuid(zookd_uid, zookd_uid, zookd_uid) < 0)
            err(1, "setresuid");

        /* Execute zookd with port and socket FD as arguments */
        char fd_str[32];
        snprintf(fd_str, sizeof(fd_str), "%d", svc_sock[0]);
        extern char **environ;
        execle("./zookd", "zookd", port, fd_str, NULL, environ);
        err(1, "execle zookd");
    }

    /* Launch auth-server.py */
    authsvc_pid = fork();
    if (authsvc_pid < 0)
        err(1, "fork auth-server.py");

    if (authsvc_pid == 0) {
        /* Child: auth-server.py */
        /* Set UID/GID for auth-server.py (1003) */
        uid_t authsvc_uid = 1003, authsvc_gid = 11111;
        if (setgroups(1, &authsvc_gid) < 0)
            err(1, "setgroups authsvc");
        if (setresgid(authsvc_gid, authsvc_gid, authsvc_gid) < 0)
            err(1, "setresgid authsvc");
        if (setresuid(authsvc_uid, authsvc_uid, authsvc_uid) < 0)
            err(1, "setresuid authsvc");

        /* Execute auth-server.py with dummy fd and socket path */
        extern char **environ;
        execle("./zoobar/auth-server.py", "auth-server.py", "0", "/authsvc/sock", NULL, environ);
        err(1, "execle ./zoobar/auth-server.py");
    }

    /* Parent: close both ends of socket pair */
    close(svc_sock[0]);
    close(svc_sock[1]);

    /* Launch bank-server.py */
    pid_t banksvc_pid = fork();
    if (banksvc_pid < 0)
        err(1, "fork bank-server.py");

    if (banksvc_pid == 0) {
        /* Child: bank-server.py */
        /* Set UID/GID for bank-server.py (44444) */
        uid_t banksvc_uid = 44444, banksvc_gid = 11111;
        if (setgroups(1, &banksvc_gid) < 0)
            err(1, "setgroups banksvc");
        if (setresgid(banksvc_gid, banksvc_gid, banksvc_gid) < 0)
            err(1, "setresgid banksvc");
        if (setresuid(banksvc_uid, banksvc_uid, banksvc_uid) < 0)
            err(1, "setresuid banksvc");

        /* Execute bank-server.py with dummy fd and socket path */
        extern char **environ;
        execle("./zoobar/bank-server.py", "bank-server.py", "0", "/banksvc/sock", NULL, environ);
        err(1, "execle ./zoobar/bank-server.py");
    }

    fprintf(stderr, "zookld: Launched zookd (PID %d), zooksvc (PID %d), auth-server.py (PID %d) and bank-server.py (PID %d)\n",
            zookd_pid, zooksvc_pid, authsvc_pid, banksvc_pid);

    /* Set up SIGCHLD handler */
    struct sigaction sa;
    sa.sa_handler = sigchld_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART | SA_NOCLDSTOP;
    if (sigaction(SIGCHLD, &sa, NULL) < 0)
        err(1, "sigaction");

    for (;;) {
        sleep(10);
    }

    return 0;
}


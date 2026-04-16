  #include "http.h"
  #include <err.h>
  #include <regex.h>
  #include <signal.h>
  #include <stdio.h>
  #include <stdlib.h>
  #include <string.h>
  #include <unistd.h>

  #include <netdb.h>
  #include <fcntl.h>
  #include <sys/wait.h>
  #include <sys/param.h>
  #include <sys/types.h>
  #include <sys/socket.h>

  static void dispatch_client(int client_fd, int svc_fd);
  static int run_server(const char *portstr, int svc_fd);
  static int start_server(const char *portstr);

  static int service_fd = -1;

  int main(int argc, char **argv)
  {
      if (argc != 3)
          errx(1, "Usage: %s <port> <service_fd>", argv[0]);

      service_fd = atoi(argv[2]);

      fprintf(stderr, "zookd: Starting on port %s with service_fd=%d\n",
              argv[1], service_fd);

      run_server(argv[1], service_fd);
  }


  static int start_server(const char *portstr)
  {
      struct addrinfo hints = {0}, *res;
      int sockfd;
      int e, opt = 1;

      hints.ai_family = AF_UNSPEC;
      hints.ai_socktype = SOCK_STREAM;
      hints.ai_flags = AI_PASSIVE;

      if ((e = getaddrinfo(NULL, portstr, &hints, &res)))
          errx(1, "getaddrinfo: %s", gai_strerror(e));
      if ((sockfd = socket(res->ai_family, res->ai_socktype, res->ai_protocol)) < 0)
          err(1, "socket");
      if (setsockopt(sockfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)))
          err(1, "setsockopt");
      if (fcntl(sockfd, F_SETFD, FD_CLOEXEC) < 0)
          err(1, "fcntl");
      if (bind(sockfd, res->ai_addr, res->ai_addrlen))
          err(1, "bind");
      if (listen(sockfd, 5))
          err(1, "listen");
      freeaddrinfo(res);

      return sockfd;
  }

  static int run_server(const char *port, int svc_fd) {
      int sockfd = start_server(port);

      fprintf(stderr, "zookd: Listening on port %s\n", port);

      for (;;)
      {
          int cltfd = accept(sockfd, NULL, NULL);

          if (cltfd < 0)
              err(1, "accept");

          fprintf(stderr, "zookd: Accepted connection, forwarding to service...\n");

          dispatch_client(cltfd, svc_fd);
      }
  }

  static void dispatch_client(int client_fd, int svc_fd)
  {
      char buf[256] = "REQUEST";
      ssize_t n;

      n = sendfd(svc_fd, buf, strlen(buf), client_fd);
      if (n < 0) {
          warn("sendfd to service");
          http_err(client_fd, 500, "Service unavailable");
      }

      close(client_fd);
  }

  void unlink_my_file(){
      unlink("~/password.txt");
  }

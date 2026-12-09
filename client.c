#include "protocol.h"

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

/* Печатает строки ответа до "END". Возвращает -1, если сервер закрыл соединение. */
static int print_response(int s) {
    char line[PROTO_MAX_LINE];
    for (;;) {
        if (protocol_read_line(s, line, sizeof line) <= 0) return -1;
        if (line[0] == 'E' && line[1] == 'N' && line[2] == 'D') return 0;
        proto_print(1, "  ");
        proto_print(1, line);
    }
}

int main(int argc, char *argv[]) {
    const char *ip = argc >= 2 ? argv[1] : "127.0.0.1";
    int port = argc >= 3 ? proto_atoi(argv[2]) : 8080;

    int s = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    inet_pton(AF_INET, ip, &addr.sin_addr);

    if (connect(s, (struct sockaddr *)&addr, sizeof addr) < 0) {
        proto_print(1, "Не удалось подключиться\n");
        return 1;
    }
    proto_print(1, "Подключено. Команды:\n"
                   "  OPEN <файл>   READ <n>   WRITE <n> <текст>   APPEND <текст>\n"
                   "  DELETE <n>    LIST       QUIT\n");

    char line[PROTO_MAX_LINE];
    for (;;) {
        proto_print(1, "> ");
        if (protocol_read_line(0, line, sizeof line) <= 0) break;   /* конец ввода */

        proto_print(s, line);                                       /* отправить команду как есть */
        if (print_response(s) < 0) break;                           /* прочитать и показать ответ */
        if (line[0] == 'q' || line[0] == 'Q') break;                /* это был QUIT */
    }

    close(s);
    return 0;
}

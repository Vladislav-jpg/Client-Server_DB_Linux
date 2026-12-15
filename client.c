#include "protocol.h"

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
/* Печатает строки ответа до "END". Возвращает -1, если сервер закрыл соединение. */
static int print_response(int socket) {
    char line[PROTO_MAX_LINE];
    for (;;) {
        ssize_t bytes = protocol_read_line(socket, line, sizeof line);
        if (bytes <= 0) return -1;
        //if (protocol_read_line(socket, line, sizeof line) <= 0) return -1;
        if (line[0] == 'E' && line[1] == 'N' && line[2] == 'D') return 0;
        proto_print(1, "  ");
        proto_print(1, line);
    }
}

int main(int argc, char *argv[]) {

    const char *ip = "127.0.0.1";
    if (argc >= 2) {
        ip = argv[1];
    }

    int port = 8080;
    if (argc >= 3) {
        port = proto_atoi(argv[2]);
    }

    int sock = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET; //IPV4
    addr.sin_port = htons((unsigned short)port); //PORT
    inet_pton(AF_INET, ip, &addr.sin_addr); //перевод IP строки в байт код

    if (connect(sock, (struct sockaddr *)&addr, sizeof addr) < 0) {
        proto_print(1, "Не удалось подключиться\n");
        return 1;
    }
    proto_print(1, "Подключено. Команды:\n"
                   "  OPEN <файл>   READ <n>   WRITE <n> <текст>   APPEND <текст>\n"
                   "  DELETE <n>    LIST       QUIT\n");

    char line[PROTO_MAX_LINE];
    for (;;) {
        proto_print(1, "> ");
        ssize_t bytes = protocol_read_line(0, line, sizeof line); //Прочитать строку
        if (bytes <= 0) break;

        proto_print(sock, line);                                       /* отправить команду как есть */
        int response = print_response(sock); //вывести строки из сокета 
        if (response < 0) break; // проверить был ли ответ вообще
        if (line[0] == 'q' || line[0] == 'Q') break;                /* это был QUIT */
    }

    close(sock);
    return 0;
}

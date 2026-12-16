#include "protocol.h"

#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include "db.h"
/* Отправляет клиенту "ERROR <причина>" */
static void send_error(int cs, int rc) {
    proto_print(cs, "ERROR ");
    if (rc == NO_DATA)       proto_print(cs, "Запись не найдена\n");
    else if (rc == Error_KEY) proto_print(cs, "Неверный номер записи\n");
    else                     proto_print(cs, "Ошибка базы данных\n");
}

/* Выполняет команду и отправляет ответ (без строки END) */
static void execute(int cs, int *db_fd, const ProtocolRequest *rq) {
    char tmp[DB_MAX_RECORD_LEN];
    unsigned n = rq->record_number;
    int rc = 0;

    /* 1. Выполнить операцию в базе */
    switch (rq->type) {
    case CMD_OPEN:
        rc = db_open(rq->argument_text);
        if (rc >= 0) {
            if (*db_fd >= 0) close(*db_fd);
            *db_fd = rc;
            rc = 0;
        }
        break;
    case CMD_READ:   rc = db_read(*db_fd, n, tmp, sizeof tmp);   break;
    case CMD_WRITE:  rc = db_write(*db_fd, n, rq->argument_text); break;
    case CMD_APPEND: rc = db_append(*db_fd, rq->argument_text);
                     n = db_last();
                     break;
    case CMD_DELETE: rc = db_delete(*db_fd, n);break;
    default:         break;
    }

    /*ошибки*/
    if (rc < 0) {
        send_error(cs, rc);
        return;
    }
    proto_print(cs, "OK\n");

    if (rq->type == CMD_READ || rq->type == CMD_WRITE || rq->type == CMD_APPEND)
        db_print(*db_fd, n);
    else if (rq->type == CMD_LIST)
        db_print(*db_fd);
}

/* Обслуживает одного клиента, пока он не отключится */
static void serve(int cs, int *db_fd) {
    char line[PROTO_MAX_LINE];
    ProtocolRequest rq;

    while (protocol_read_line(cs, line, sizeof line) > 0) {
        if (protocol_parse_request(line, &rq) != 0) {
            proto_print(cs, "ERROR Неверная команда\n");
        } else if (rq.type == CMD_QUIT) {
            proto_print(cs, "OK\nEND\n");
            return;
        } else {
            execute(cs, db_fd, &rq);
        }
        proto_print(cs, "END\n");
    }
}

int main(int argc, char *argv[]) {
    int port = argc >= 2 ? proto_atoi(argv[1]) : 8080;

    int ls = socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);

    if (bind(ls, (struct sockaddr *)&addr, sizeof addr) < 0) {
        proto_print(2, "Не удалось занять порт\n");
        return 1;
    }
    listen(ls, 1);

    int saved_stdout = dup(1);
    int db_fd = -1;

    for (;;) {
        int cs = accept(ls, NULL, NULL);
        dup2(cs, 1);
        serve(cs, &db_fd);
        dup2(saved_stdout, 1);
        close(cs);
    }
}

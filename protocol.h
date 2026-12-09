#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stddef.h>
#include <sys/types.h>
#include "db.h"

/*
 * Протокол: одна команда = одна строка, заканчивается '\n'.
 *
 *   OPEN <файл>   READ <n>   WRITE <n> <текст>   APPEND <текст>
 *   DELETE <n>    LIST       QUIT
 *
 * Ответ на каждую команду:
 *   первая строка: "OK" или "ERROR <причина>"
 *   дальше (если есть данные): строки "<n>: <текст>"
 *   последняя строка: "END"
 */

#define PROTO_MAX_LINE 2048

typedef enum {
    CMD_UNKNOWN = 0,
    CMD_OPEN, CMD_READ, CMD_WRITE, CMD_APPEND, CMD_DELETE, CMD_LIST, CMD_QUIT
} CommandType;

typedef struct {
    CommandType type;
    unsigned record_number;                 /* для READ, WRITE, DELETE */
    char argument_text[PROTO_MAX_LINE];     /* имя файла (OPEN) или текст записи (WRITE, APPEND) */
} ProtocolRequest;

/* Разбирает строку в команду. 0 - успех, -1 - строка непонятна. */
int     protocol_parse_request(const char *line, ProtocolRequest *rq);

/* Читает строку до '\n' включительно. Возвращает 0, если соединение закрыто. */
ssize_t protocol_read_line(int fd, char *buf, size_t max);

/* Записывает строку в fd (экран или сокет) */
void    proto_print(int fd, const char *s);

/* Число из строки из цифр: "8080" -> 8080 */
int     proto_atoi(const char *s);

#endif

#include "protocol.h"

#include <unistd.h>

/* ---------- мелкие помощники ---------- */

static size_t str_len(const char *s) {
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

static int is_space(char c) {
    return c == ' ' || c == '\t';
}
static int is_end(char c) {
    return c == '\0' || c == '\n' || c == '\r';
}
static int is_digit(char c) {
    return c >= '0' && c <= '9';
}

static int equals(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++; b++;
    }
    return *a == *b;
}

static void skip_spaces(const char **p) {
    while (is_space(**p)) (*p)++;
}

/* Читает число с позиции *p и сдвигает *p за него. 0 - если там нет цифр. */
static int read_number(const char **pos, unsigned *out) {
    const char *str = *pos;
    if (!is_digit(str[0])) {
        return 0;
    }

    unsigned result = 0;
    int i = 0;
    while (is_digit(str[i])) {
        unsigned digit = (unsigned)(str[i] - '0');
        result = result * 10 + digit;
        i++;
    }

    *pos = str + i;
    *out = result;
    return 1;
}

int proto_atoi(const char *s) {
    int result = 0;
    int i = 0;
    while (is_digit(s[i])) {
        const int digit = s[i] - '0';
        result = result * 10 + digit;
        i++;
    }
    return result;
}

void proto_print(int fd, const char *s) {
    write(fd, s, str_len(s));
}

/* ---------- разбор команды ---------- */

int protocol_parse_request(const char *line, ProtocolRequest *rq) {
    rq->type = CMD_UNKNOWN;
    rq->record_number = 0;
    rq->argument_text[0] = '\0';

    /* 1. Первое слово - название команды (в верхнем регистре) */
    const char *p = line;
    skip_spaces(&p);

    char cmd[16];
    int c = 0;
    while (!is_end(*p) && !is_space(*p) && c < 15) {
        char ch = *p++;
        cmd[c++] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 'a' + 'A') : ch;
    }
    cmd[c] = '\0';
    skip_spaces(&p);

    /* 2. По названию определяем, какие аргументы нужны */
    CommandType type;
    int need_number = 0, need_text = 0;

    if      (equals(cmd, "OPEN"))   { type = CMD_OPEN;   need_text = 1; }
    else if (equals(cmd, "READ"))   { type = CMD_READ;   need_number = 1; }
    else if (equals(cmd, "WRITE"))  { type = CMD_WRITE;  need_number = 1; need_text = 1; }
    else if (equals(cmd, "APPEND")) { type = CMD_APPEND; need_text = 1; }
    else if (equals(cmd, "DELETE")) { type = CMD_DELETE; need_number = 1; }
    else if (equals(cmd, "LIST"))   { type = CMD_LIST; }
    else if (equals(cmd, "QUIT"))   { type = CMD_QUIT; }
    else return -1;

    /* 3. Читаем аргументы */
    if (need_number) {
        if (!read_number(&p, &rq->record_number)) return -1;
        skip_spaces(&p);
    }
    if (need_text) {                             /* текст - всё до конца строки */
        int i = 0;
        while (!is_end(*p)) rq->argument_text[i++] = *p++;
        rq->argument_text[i] = '\0';
        if (i == 0) return -1;
    }

    rq->type = type;
    return 0;
}

/* ---------- чтение строки ---------- */

/* Читает по одному байту до '\n' (из сокета или с клавиатуры). */
ssize_t protocol_read_line(int fd, char *buf, size_t max) {
    size_t n = 0;
    while (n + 1 < max) {
        char ch;
        if (read(fd, &ch, 1) <= 0) break;        /* соединение закрыто или ошибка */
        buf[n++] = ch;
        if (ch == '\n') break;
    }
    buf[n] = '\0';
    return (ssize_t)n;
}

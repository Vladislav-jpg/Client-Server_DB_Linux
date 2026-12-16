#include "protocol.h"
#include <unistd.h>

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

//читает число и записывает 0 если нет чисел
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

// запись команды в структуру
int protocol_parse_request(const char *line, ProtocolRequest *request) {
    //Очистка структуры
    request->type = CMD_UNKNOWN;
    request->record_number = 0;
    request->argument_text[0] = '\0';

    //команда без пробелов в начале
    const char *string = line;
    skip_spaces(&string);

    char command[16];
    int commandLength = 0;
    while (!is_end(*string) && !is_space(*string) && commandLength < 15) {
        char ch = *string;
        string++;
        command[commandLength] = ch;
        commandLength++;
    }
    command[commandLength] = '\0';
    skip_spaces(&string);

    //определение команды и нужных аргументов
    CommandType type;
    int need_number = 0, need_text = 0;

    if      (equals(command, "OPEN"))   { type = CMD_OPEN;   need_text = 1; }
    else if (equals(command, "READ"))   { type = CMD_READ;   need_number = 1; }
    else if (equals(command, "WRITE"))  { type = CMD_WRITE;  need_number = 1; need_text = 1; }
    else if (equals(command, "APPEND")) { type = CMD_APPEND; need_text = 1; }
    else if (equals(command, "DELETE")) { type = CMD_DELETE; need_number = 1; }
    else if (equals(command, "LIST"))   { type = CMD_LIST; }
    else if (equals(command, "QUIT"))   { type = CMD_QUIT; }
    else return -1;

    //чтение аргументов
    if (need_number) {
        int has_number = read_number(&string, &request->record_number);
        if (!has_number) {
            return -1;
        }
        skip_spaces(&string);
    }

    if (need_text) {
        int textLength = 0;
        while (!is_end(*string)) {
            request->argument_text[textLength] = *string;
            textLength++;
            string++;
        }
        request->argument_text[textLength] = '\0';

        if (textLength == 0) {
            return -1;
        }
    }

    request->type = type;
    return 0;
}

//читает побайтово и записывает в массив символов
ssize_t protocol_read_line(int fd, char *buf, size_t max) {
    size_t count = 0;
    while (count + 1 < max) {
        char ch;
        size_t bytes = read(fd, &ch, 1);
        if (bytes <= 0) break; //соединение закрыто
        buf [count] = ch;
        count++;
        if (ch == '\n') break;
    }
    buf[count] = '\0';
    return (ssize_t)count;
}

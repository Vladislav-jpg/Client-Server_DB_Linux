#ifndef DB_H
#define DB_H

#include <unistd.h>
#include <fcntl.h>

/* ошибки */
#define Error_file_open -1
#define Error_KEY -2
/* [ИЗМ] новые коды ошибок */
#define Error_IO -3             /* сбой read/write/lseek */
#define Error_FILE_DAMAGED -4   /* файл повреждён или оборван */
#define Error_TEXT -5           /* текст NULL или слишком длинный */

#define NO_DATA -100

#define MAX_KEY 100

/* [ИЗМ] нужны protocol.h и серверу */
#define DB_MAX_PATH 256
#define DB_MAX_RECORD_LEN 1024

int  db_open(const char *path);
int  db_read(int fd, unsigned num, char *out, unsigned size);
int  db_write(int fd, unsigned num, const char *data);
int  db_append(int fd, const char *data);
int  db_delete(int fd, unsigned num);
void db_print1(int fd);
void db_print2(int fd, unsigned key);

/* [ИЗМ] новая функция: наибольший номер записи (серверу нужен для LIST и APPEND) */
unsigned db_last(void);

#define PICK(_1, _2, NAME, ...) NAME
#define db_print(...) PICK(__VA_ARGS__, db_print2, db_print1, 0)(__VA_ARGS__)

#endif

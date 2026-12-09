#include "db.h"      /* [ИЗМ] было "DB.H": на Linux имя файла db.h */

typedef struct { unsigned int length, key; } Header;
typedef struct { off_t offset; int exists; } Index;

/* [ИЗМ] размер таблицы в начале файла */
#define TABLE_SIZE ((off_t)((MAX_KEY + 1) * sizeof(Index)))

static unsigned int last = 0;

static unsigned int slen(const char *s) {
    unsigned int n = 0;
    while (s[n]) n++;
    return n;
}

/* [ИЗМ] новая: прочитать ровно n байт с позиции pos. 0 - успех, иначе код ошибки */
static int io_read(int fd, off_t pos, void *buf, size_t n) {
    char *p = buf;
    if (lseek(fd, pos, SEEK_SET) < 0) return Error_IO;
    while (n > 0) {
        ssize_t r = read(fd, p, n);
        if (r < 0) return Error_IO;
        if (r == 0) return Error_FILE_DAMAGED;   /* файл короче, чем должен быть */
        p += r;
        n -= (size_t)r;
    }
    return 0;
}

/* [ИЗМ] новая: записать ровно n байт с позиции pos */
static int io_write(int fd, off_t pos, const void *buf, size_t n) {
    const char *p = buf;
    if (lseek(fd, pos, SEEK_SET) < 0) return Error_IO;
    while (n > 0) {
        ssize_t w = write(fd, p, n);
        if (w <= 0) return Error_IO;
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

/* [ИЗМ] было void, теперь возвращает код ошибки */
static int get_idx(int fd, unsigned key, Index *e) {
    return io_read(fd, (off_t)(key * sizeof(Index)), e, sizeof *e);
}

/* [ИЗМ] было void, теперь возвращает код ошибки */
static int set_idx(int fd, unsigned key, const Index *e) {
    return io_write(fd, (off_t)(key * sizeof(Index)), e, sizeof *e);
}

/* [ИЗМ] было void; last меняется только при успехе, чтобы сбой не портил состояние */
static int find_last(int fd) {
    Index e;
    int rc;
    for (unsigned k = MAX_KEY; k >= 1; k--) {
        rc = get_idx(fd, k, &e);
        if (rc < 0) return rc;
        if (e.exists) { last = k; return 0; }
    }
    last = 0;
    return 0;
}

/* [ИЗМ] было void; проверки всех шагов, при сбое хвост файла обрезается */
static int put_rec(int fd, unsigned key, const char *data) {
    unsigned int len = slen(data);
    Header h = { (unsigned int)(sizeof h + len), key };
    Index e;
    char *c = (char *)&e;
    for (size_t i = 0; i < sizeof e; i++) c[i] = 0;  /* чтобы выравнивание не писало мусор */

    off_t off = lseek(fd, 0, SEEK_END);
    if (off < 0) return Error_IO;
    if (off < TABLE_SIZE) return Error_FILE_DAMAGED;

    e.offset = off;
    e.exists = 1;

    int rc = io_write(fd, off, &h, sizeof h);
    if (rc == 0 && len > 0) rc = io_write(fd, off + (off_t)sizeof h, data, len);
    if (rc == 0) rc = set_idx(fd, key, &e);   /* таблица обновляется последней */

    if (rc < 0) {
        if (ftruncate(fd, off) != 0) { /* откат не удался: хвост останется мусором */ }
        return rc;
    }
    if (key > last) last = key;
    return 0;
}

unsigned db_last(void) {            /* [ИЗМ] новая */
    return last;
}

int db_open(const char *path) {
    if (path == NULL || path[0] == '\0' || slen(path) >= DB_MAX_PATH)   /* [ИЗМ] */
        return Error_file_open;

    int fd = open(path, O_RDWR | O_CREAT, 0644);
    if (fd < 0) return Error_file_open;

    /* [ИЗМ] размер файла проверяется: при -1 нельзя гадать, новый файл или нет */
    off_t size = lseek(fd, 0, SEEK_END);
    if (size < 0) { close(fd); return Error_IO; }

    if (size == 0) {
        Index e;
        char *c = (char *)&e;
        for (size_t i = 0; i < sizeof e; i++) c[i] = 0;
        for (unsigned k = 0; k <= MAX_KEY; k++) {
            if (set_idx(fd, k, &e) < 0) {                  /* [ИЗМ] */
                if (ftruncate(fd, 0) != 0) { }
                close(fd);
                return Error_IO;
            }
        }
    } else if (size < TABLE_SIZE) {                        /* [ИЗМ] файл оборван или другой MAX_KEY */
        close(fd);
        return Error_FILE_DAMAGED;
    }

    int rc = find_last(fd);                                /* [ИЗМ] */
    if (rc < 0) { close(fd); return rc; }
    return fd;
}

int db_read(int fd, unsigned num, char *out, unsigned size) {
    if (fd < 0) return Error_file_open;                    /* [ИЗМ] */
    if (out == NULL || num < 1 || num > MAX_KEY || size == 0) return Error_KEY;

    Index e;
    int rc = get_idx(fd, num, &e);
    if (rc < 0) return rc;                                 /* [ИЗМ] */
    if (!e.exists) return NO_DATA;
    if (e.offset < TABLE_SIZE) return Error_FILE_DAMAGED;  /* [ИЗМ] адрес внутри таблицы */

    Header h;
    rc = io_read(fd, e.offset, &h, sizeof h);              /* [ИЗМ] */
    if (rc < 0) return rc;
    /* [ИЗМ] проверка заголовка: длина разумная, ключ свой */
    if (h.length < sizeof h || h.length - sizeof h > DB_MAX_RECORD_LEN || h.key != num)
        return Error_FILE_DAMAGED;

    unsigned int len = h.length - sizeof h;
    if (len > size - 1) len = size - 1;
    if (len > 0) {
        rc = io_read(fd, e.offset + (off_t)sizeof h, out, len);   /* [ИЗМ] */
        if (rc < 0) return rc;
    }
    out[len] = 0;
    return len;
}

int db_write(int fd, unsigned num, const char *data) {
    if (fd < 0) return Error_file_open;                    /* [ИЗМ] */
    if (num < 1 || num > MAX_KEY) return Error_KEY;
    if (data == NULL || slen(data) >= DB_MAX_RECORD_LEN) return Error_TEXT;   /* [ИЗМ] */

    for (unsigned k = last + 1; k < num; k++) {
        int rc = put_rec(fd, k, "");
        if (rc < 0) return rc;                             /* [ИЗМ] */
    }
    int rc = put_rec(fd, num, data);
    if (rc < 0) return rc;                                 /* [ИЗМ] */
    return 0;
}

int db_append(int fd, const char *data) {
    return db_write(fd, last + 1, data);
}

int db_delete(int fd, unsigned num) {
    if (fd < 0) return Error_file_open;                    /* [ИЗМ] */
    if (num < 1 || num > MAX_KEY) return Error_KEY;

    Index e;
    int rc = get_idx(fd, num, &e);
    if (rc < 0) return rc;                                 /* [ИЗМ] */
    if (!e.exists) return NO_DATA;

    e.exists = 0;
    rc = set_idx(fd, num, &e);
    if (rc < 0) return rc;                                 /* [ИЗМ] */
    return find_last(fd);                                  /* [ИЗМ] результат возвращается */
}

/* [ИЗМ] новая: вывод с проверкой write */
static int out_all(const void *buf, size_t n) {
    const char *p = buf;
    while (n > 0) {
        ssize_t w = write(1, p, n);
        if (w <= 0) return -1;
        p += w;
        n -= (size_t)w;
    }
    return 0;
}

/* вывод одной записи по ключу */
void db_print2(int fd, unsigned key) {
    char buf[256], num[10];
    int len = db_read(fd, key, buf, sizeof buf);
    if (len < 0) return;

    int n = 0;
    for (unsigned v = key; v; v /= 10) num[n++] = '0' + v % 10;
    while (n) if (out_all(&num[--n], 1) < 0) return;       /* [ИЗМ] */

    if (out_all(": ", 2) < 0) return;                      /* [ИЗМ] */
    if (out_all(buf, (size_t)len) < 0) return;             /* [ИЗМ] */
    out_all("\n", 1);                                      /* [ИЗМ] */
}

/* вывод всех записей */
void db_print1(int fd) {
    for (unsigned k = 1; k <= last; k++)
        db_print2(fd, k);
}

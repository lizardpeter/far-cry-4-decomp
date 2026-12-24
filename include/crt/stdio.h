#pragma once
#include <stdarg.h>
#include "crt.h"
typedef struct _iobuf {
    char* _ptr;
    int _cnt;
    char* _base;
    int _flag, _file, _charbuf, _bufsiz;
    char* _tmpfname;
} FILE;
CRT FILE* __iob_func(void);
#define stdin (&__iob_func()[0])
#define stdout (&__iob_func()[1])
#define stderr (&__iob_func()[2])
#define EOF (-1)
#define BUFSIZ 512
CRT int sprintf(char* out, const char* format, ...);
CRT int fprintf(FILE* file, const char* format, ...);
CRT int printf(const char* format, ...);
CRT int sscanf(const char* s, const char* format, ...);
CRT int vsprintf(char* out, const char* format, va_list args);
CRT int _vsnprintf(char* out, size_t size, const char* format, va_list args);
CRT int _snprintf(char* out, size_t size, const char* format, ...);
CRT FILE* fopen(const char* path, const char* mode);
CRT FILE* freopen(const char* path, const char* mode, FILE* file);
CRT int fclose(FILE* file);
CRT size_t fread(void* to, size_t size, size_t count, FILE* file);
CRT size_t fwrite(const void* from, size_t size, size_t count, FILE* file);
CRT int fflush(FILE* file);
CRT int feof(FILE* file);
CRT int ferror(FILE* file);
CRT int fputs(const char* s, FILE* file);
CRT char* fgets(char* to, int size, FILE* file);
CRT int getc(FILE* file);
CRT int ungetc(int c, FILE* file);
CRT int fseek(FILE* file, long offset, int origin);
CRT long ftell(FILE* file);
CRT FILE* tmpfile(void);
CRT FILE* _popen(const char* command, const char* mode);
CRT int _pclose(FILE* file);
CRT int fscanf(FILE* file, const char* format, ...);
CRT void clearerr(FILE* file);
CRT int setvbuf(FILE* file, char* buffer, int mode, size_t size);
CRT int remove(const char* path);
CRT int rename(const char* from, const char* to);
CRT char* tmpnam(char* path);
#define L_tmpnam 14
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#define _IOFBF 0
#define _IOLBF 0x40
#define _IONBF 4

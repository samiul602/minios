/* programs.h - demo programs that the shell can start with "run". */
#ifndef PROGRAMS_H
#define PROGRAMS_H
typedef struct {
    const char *name;
    void (*entry)(void);
    const char *description;
} program_t;

extern const program_t programs[];
extern const int program_count;
const program_t *program_find(const char *name);
#endif

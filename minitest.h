/* minitest.h -- 单头文件 C 单元测试框架；GCC/Clang 走 section，tcc 走构造器 */
#ifndef MINITEST_H
#define MINITEST_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern int g_argc; extern char **g_argv;

typedef struct Test { const char *name; void (*fn)(void); struct Test *next; } Test;
extern Test *g_minitest_head;   /* tcc 注册链表头 */

#define ASSERT(cond)      do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)
#define ASSERT_TRUE(x)    ASSERT(x)
#define ASSERT_EQ(a, b)   ASSERT((a) == (b))
#define ASSERT_STREQ(a,b) ASSERT(strcmp((a),(b)) == 0)

/* tcc 自定义 section 进只读段→DT_TEXTREL(Android 拒载)，改用构造器注册 */
#ifdef __TINYC__
#define TEST(s,n) \
    static void s##_##n(void); \
    static Test __t_##s##n = { #s "." #n, s##_##n, 0 }; \
    __attribute__((constructor)) static void __r_##s##n(void) { \
        __t_##s##n.next = g_minitest_head; g_minitest_head = &__t_##s##n; } \
    static void s##_##n(void)
#else
extern void *__start_testsec, *__stop_testsec;
#define TEST(s,n) \
    static void s##_##n(void); \
    static const Test __t_##s##n \
        __attribute__((used, section("testsec"))) = { #s "." #n, s##_##n, 0 }; \
    static void s##_##n(void)
#endif

#ifdef MINITEST_IMPLEMENTATION
#ifdef __TINYC__
Test *g_minitest_head __attribute__((weak));  /* 多实现 TU 时合并 */
#endif

/* 收集全部测试为数组（tcc 链表头插逆序→翻转；section 天然有序） */
static Test **mt_collect(size_t *n) __attribute__((unused));
static Test **mt_collect(size_t *n) {
#ifdef __TINYC__
    size_t c = 0, i; Test *t, **a;
    for (t = g_minitest_head; t; t = t->next) c++;
    a = (Test**)malloc((c ? c : 1) * sizeof *a);
    for (t = g_minitest_head, i = 0; t; t = t->next) a[i++] = t;
    for (i = 0; i < c / 2; i++) { Test *x = a[i]; a[i] = a[c-1-i]; a[c-1-i] = x; }
#else
    size_t c, i; Test *b = (Test*)&__start_testsec, *e = (Test*)&__stop_testsec, **a;
    c = (size_t)(e - b);
    a = (Test**)malloc((c ? c : 1) * sizeof *a);
    for (i = 0; i < c; i++) a[i] = &b[i];
#endif
    *n = c; return a;
}

#define RUN_ALL_TESTS(argc, argv) do { \
    size_t n, i; int c, k; Test **a = mt_collect(&n); \
    g_argc = (argc); g_argv = (argv); \
    if (!n) { puts("No tests"); break; } \
    printf("\n===== Tests =====\n"); \
    for (i = 0; i < n; i++) printf("%2zu : %s\n", i + 1, a[i]->name); \
    printf("# (0=all, ENTER=quit): "); fflush(stdout); \
    c = getchar(); \
    if (c == '\n' || c == EOF) break; \
    ungetc(c, stdin); \
    if (scanf("%d", &k) != 1) break; \
    while (getchar() != '\n'); \
    if (k < 0 || (size_t)k > n) { puts("Bad#"); break; } \
    for (i = k ? k - 1 : 0; i < (k ? k : n); i++) { \
        printf("[RUN] %s\n", a[i]->name); a[i]->fn(); \
        printf("[OK] %s\n", a[i]->name); } \
    free(a); \
} while (0)
#endif /* MINITEST_IMPLEMENTATION */
#endif /* MINITEST_H */

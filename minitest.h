#ifndef MINITEST_H
#define MINITEST_H
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* ============ 所有编译单元通用 ============ */

extern int g_argc;
extern char **g_argv;

typedef struct Test {
    const char *name;
    void (*fn)(void);
    struct Test *next;   /* tcc 构造器注册用链表；section 方式下恒为 0 */
} Test;

/* tcc 构造器注册的链表头（实现单元以 weak 定义，链接器合并多份） */
extern Test *g_minitest_head;

#define ASSERT(cond)      do { if (!(cond)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)
#define ASSERT_TRUE(x)    ASSERT(x)
#define ASSERT_EQ(a, b)   ASSERT((a) == (b))
#define ASSERT_STREQ(a,b) ASSERT(strcmp((a),(b)) == 0)

#ifdef __TINYC__
/* tcc：自定义 section 一律被放进只读段，指向它的重定位会生成 DT_TEXTREL，
   Android 动态链接器直接拒绝（"has text relocations"）。
   因此 tcc 改用构造器在启动时把测试链进全局链表 —— 数据落在可写段，无 TEXTREL。 */
#define TEST(suite, name)                       \
    static void suite##_##name(void);           \
    static Test __t_##suite##name = {           \
        #suite "." #name, suite##_##name, 0 };  \
    __attribute__((constructor)) static void    \
        __r_##suite##name(void) {               \
        __t_##suite##name.next = g_minitest_head; \
        g_minitest_head = &__t_##suite##name;   \
    }                                           \
    static void suite##_##name(void)
#else
/* GCC / Clang：链接器为 section testsec 自动生成 __start_testsec / __stop_testsec
   边界符号，运行时把 [start, stop) 当数组遍历。
   注意必须带 used：clang 会把未被引用的 static 变量直接从对象文件丢弃，
   导致 section 消失、边界符号未定义（undefined symbol: __start_testsec）。 */
extern void *__start_testsec;
extern void *__stop_testsec;
#define TEST(suite, name)                       \
    static void suite##_##name(void);           \
    static const Test __t_##suite##name         \
        __attribute__((used, section("testsec"))) = { \
            #suite "." #name, suite##_##name, 0 }; \
    static void suite##_##name(void)
#endif /* __TINYC__ */

/* ============ 实现块：仅一个编译单元（test_main.c）定义 ============ */

#ifdef MINITEST_IMPLEMENTATION

#ifdef __TINYC__
/* weak：即便多个编译单元都带着本宏编译，定义也只会合并成一个 */
Test *g_minitest_head __attribute__((weak));
#endif

/* 收集全部测试到 malloc 数组（统一 section 与链表两种来源），返回数量 */
static Test **minitest_collect(size_t *out_n) {
#ifdef __TINYC__
    size_t n = 0;
    for (Test *t = g_minitest_head; t; t = t->next) n++;
    Test **arr = (Test**)malloc((n ? n : 1) * sizeof(Test*));
    size_t i = 0;
    for (Test *t = g_minitest_head; t; t = t->next) arr[i++] = t;
    /* 头插法导致逆序，翻转使显示顺序 = 定义顺序 */
    for (size_t a = 0, z = n ? n - 1 : 0; a < z; a++, z--) {
        Test *tmp = arr[a]; arr[a] = arr[z]; arr[z] = tmp;
    }
    *out_n = n;
    return arr;
#else
    Test *b = (Test*)&__start_testsec;
    Test *e = (Test*)&__stop_testsec;
    size_t n = (size_t)(e - b);
    Test **arr = (Test**)malloc((n ? n : 1) * sizeof(Test*));
    for (size_t i = 0; i < n; i++) arr[i] = &b[i];
    *out_n = n;
    return arr;
#endif
}

#define RUN_ALL_TESTS(argc, argv)                                           \
    do {                                                                    \
        g_argc = (argc);                                                    \
        g_argv = (argv);                                                    \
        size_t __n; Test **__tests = minitest_collect(&__n);                \
        if (!__n) { puts("No tests"); break; }                              \
        printf("\n\033[36m===== Tests =====\033[0m\n");                     \
        for (size_t i = 0; i < __n; ++i)                                    \
            printf("\033[33m%2zu\033[0m : %s\n", i + 1, __tests[i]->name);  \
        printf("\033[35m# (0=all, ENTER=quit): \033[0m"); fflush(stdout);   \
        int c = getchar();                                                  \
        if (c == '\n' || c == EOF) break;                                   \
        ungetc(c, stdin);                                                   \
        int k;  if (scanf("%d", &k) != 1) break;                            \
        while (getchar() != '\n');  /* 吃掉行尾 */                           \
        if (k < 0 || (size_t)k > __n) { puts("\033[31mBad#\033[0m"); break; } \
        for (size_t i = (k ? k - 1 : 0), lim = (k ? i + 1 : __n);           \
             i < lim; ++i) {                                                \
            printf("\033[32m[ RUN ]\033[0m %s\n", __tests[i]->name);        \
            __tests[i]->fn();                                               \
            printf("\033[32m[  OK ]\033[0m %s\n", __tests[i]->name);        \
        }                                                                   \
        free(__tests);                                                      \
    } while (0)

#else /* 未定义 MINITEST_IMPLEMENTATION */

#define RUN_ALL_TESTS(argc, argv) do{}while(0)

#endif /* MINITEST_IMPLEMENTATION */

#endif /* MINITEST_H */

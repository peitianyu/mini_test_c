# mini_test_c

单头文件的 C 语言单元测试框架，利用 **链接器 section 自动收集测试**，无需注册表、无需生成器。

```c
#include "minitest.h"

TEST(math, add) {
    ASSERT_EQ(2 + 2, 4);
}
```

## 特点

- 纯 C，零依赖，单头文件（`minitest.h`）
- 用 `__attribute__((section("testsec")))` 把每个测试注册进二进制，
  链接器自动生成 `__start_testsec` / `__stop_testsec` 边界符号，运行时遍历执行
- 交互式选择：列出全部测试，输入编号跑单个，`0` 跑全部，回车退出
- 断言失败打印 `FAIL 文件:行号  条件` 并以 `exit(1)` 退出（便于 CI 判断）
- 带彩色输出（自动忽略，见「无 ANSI 输出」）

## 快速开始

```sh
cc -DMINITEST_IMPLEMENTATION test_main.c sample_tests.c -o test_bin
./test_bin
```

> 编译时**必须**给所有 `.c` 文件加 `-DMINITEST_IMPLEMENTATION`：
> 头文件在未定义该宏时，`TEST` 宏退化为普通函数声明，不会注册进 section。

运行示例：

```
===== Tests =====
 1 : math.add
 2 : math.sub
 3 : str.eq
 4 : str.not_eq
 5 : bool.true_case
 6 : bool.false_case
# (0=all, ENTER=quit): 0
[ RUN ] math.add
[  OK ] math.add
...
FAIL sample_tests.c:19  strcmp(("abc"),("xyz")) == 0   # exit 1
```

## 断言宏

| 宏 | 说明 |
|---|---|
| `ASSERT(cond)` | 条件为假则失败 |
| `ASSERT_TRUE(x)` | `ASSERT(x)` 的别名 |
| `ASSERT_EQ(a, b)` | 数值相等 |
| `ASSERT_STREQ(a, b)` | 字符串相等（`strcmp`） |

## 用法

```c
TEST(suite_name, test_name) {
    // 测试体，断言失败即 exit(1)
}
```

`RUN_ALL_TESTS(argc, argv)` 写在 `main` 里（见 `test_main.c`），
它负责：打印测试清单 → 交互选择 → 逐个执行并输出 `[RUN]` / `[ OK ]`。

## 工作原理（section 收集）

1. `TEST(suite, name)` 展开为一段 `static const Test`，
   通过 `__attribute__((section("testsec")))` 放进专门的 section；
2. 链接器为 section `testsec` 生成 `__start_testsec` / `__stop_testsec` 符号；
3. 运行时把 `[start, stop)` 当数组遍历，逐个调用 `fn`。

### 为什么需要 `used`（踩坑记录）

clang 会把**未被代码引用的 `static` 变量直接从对象文件丢弃**：
注册用的 `static const Test` 只靠 section 存在、没有任何显式引用，
于是 `testsec` 在 `.o` 中根本不存在，链接报
`undefined symbol: __start_testsec`。

修复：section 属性加 `used`，强制编译器保留：

```c
__attribute__((used, section("testsec")))
```

（GCC 默认 `-O0` 下会保留未引用 static，clang 所有优化级别都会丢，
所以此修复对两者都安全。）

## 文件

| 文件 | 作用 |
|---|---|
| `minitest.h` | 框架本体（单头文件） |
| `test_main.c` | `main` 入口 + `RUN_ALL_TESTS`（实现模式） |
| `sample_tests.c` | 示例测试，含 2 个故意失败的用例 |

## 设计说明

- `main` 使用 `int main` 并 `return 0`：保证全部通过时退出码为 0（`void main` 会返回随机值，CI 无法判断成功）。
- 断言失败直接 `exit(1)`，不做 continue：简单、结果确定，适合 CI 场景。

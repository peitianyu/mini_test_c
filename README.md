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
- **GCC / Clang**：用 `__attribute__((section("testsec")))` 把测试注册进二进制，
  链接器自动生成 `__start_testsec` / `__stop_testsec` 边界符号，运行时遍历执行（零启动开销）
- **TinyCC**：自动切换为 `__attribute__((constructor))` 构造器注册（详见「tcc 支持」）
- 交互式选择：列出全部测试，输入编号跑单个，`0` 跑全部，回车退出
- 断言失败打印 `FAIL 文件:行号  条件` 并以 `exit(1)` 退出（便于 CI 判断）
- 带彩色输出

## 快速开始

```sh
cc -DMINITEST_IMPLEMENTATION test_main.c sample_tests.c -o test_bin
./test_bin
```

> `-DMINITEST_IMPLEMENTATION` 只需要给**运行器文件**（`test_main.c`）：
> 它定义 `main` 和 `RUN_ALL_TESTS`。测试文件（如 `sample_tests.c`）
> 带不带该宏都可以——`TEST` 宏的注册逻辑对所有编译单元生效。
> （全部文件都带宏编译也兼容。）

用 tcc 编译同样一句话：

```sh
tcc -DMINITEST_IMPLEMENTATION test_main.c sample_tests.c -o test_bin
```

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
它负责：收集全部测试 → 打印清单 → 交互选择 → 逐个执行并输出 `[RUN]` / `[ OK ]`。

## 工作原理

### GCC / Clang：linker section 收集

1. `TEST(suite, name)` 展开为一段 `static const Test`，
   通过 `__attribute__((used, section("testsec")))` 放进专门的 section；
2. 链接器为 section `testsec` 生成 `__start_testsec` / `__stop_testsec` 符号；
3. 运行时把 `[start, stop)` 当数组遍历，逐个调用 `fn`。

### tcc 支持

tcc 的链接器同样会为 `testsec` 生成边界符号，但 tcc 把所有自定义 section
一律放进**只读段**，指向它的重定位会生成 `DT_TEXTREL`——Android 动态链接器
直接拒绝加载（`has text relocations`），普通 Linux 上则没问题。

因此当编译器是 tcc（`__TINYC__`）时，框架自动改用构造器注册：

1. 每个 `TEST` 展开为一个 `static Test` 节点 + 一个 `__attribute__((constructor))` 注册函数；
2. 启动时（`main` 之前）注册函数把节点链进全局链表 `g_minitest_head`；
3. `RUN_ALL_TESTS` 遍历链表执行。数据落在可写段，无 TEXTREL，Android 可正常加载。

两种机制行为完全一致（本仓库在两个编译器下实测通过）。

## 踩坑记录

- **clang 会丢弃未引用的 `static` 变量**：注册用的 `static const Test` 只靠
  section 存在、没有显式引用，会被 clang 直接从对象文件丢掉，导致
  `undefined symbol: __start_testsec`。修复：section 属性加 `used`
  （GCC 默认 `-O0` 下保留未引用 static，clang 所有优化级别都丢，此修复对两者都安全）。
- **`void main` 返回随机退出码**：全部通过时 exit 26/24/32 随机，CI 无法判断成功。
  用 `int main` + `return 0`。
- **tcc 的 `#undef __attribute__` 无需保留**：tcc 原生解析 `__attribute__`，
  不是宏，旧 hack 是无效操作（已移除）。

## 编译器支持矩阵

| 工具链 | 状态 | 机制 |
|---|---|---|
| GCC / Clang（含 Termux 默认） | ✅ 实测 | linker section |
| lld / GNU ld / gold / mold 链接器 | ✅ | 生成边界符号 |
| TinyCC (tcc) | ✅ 实测（Termux aarch64） | 构造器注册 |
| MSVC (Windows) | ❌ | 无 `__attribute__`，需移植 |
| Apple clang (macOS/iOS) | ❌ | Mach-O 无边界符号机制，需移植 |

语言标准：C99 起（`for (size_t i = 0; ...)` 为 C99 特性），不支持 C++。

## 文件

| 文件 | 作用 |
|---|---|
| `minitest.h` | 框架本体（单头文件） |
| `test_main.c` | `main` 入口 + `RUN_ALL_TESTS`（实现模式） |
| `sample_tests.c` | 示例测试，含 2 个故意失败的用例 |

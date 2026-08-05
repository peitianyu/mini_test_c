#include "minitest.h"
#include <string.h>

TEST(math, add) {
    ASSERT_EQ(2 + 2, 4);
    ASSERT_EQ(0, 0);
}

TEST(math, sub) {
    ASSERT_EQ(5 - 3, 2);
}

TEST(str, eq) {
    ASSERT_STREQ("hello", "hello");
    ASSERT_STREQ("", "");
}

TEST(str, not_eq) {
    ASSERT_STREQ("abc", "xyz");  /* 故意失败，用于验证 exit code */
}

TEST(bool, true_case) {
    ASSERT_TRUE(1);
    ASSERT(1 > 0);
    ASSERT_TRUE(!0);
}

TEST(bool, false_case) {
    ASSERT_TRUE(0);  /* 故意失败 */
}

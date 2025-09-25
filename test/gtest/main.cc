#include <gtest/gtest.h>
#include <iostream>
int Add(int num1,int num2)
{
    return num1+num2;
}
TEST(测试名称1,加法测试用例)
{
    ASSERT_EQ(Add(1,1),2);//相等
    ASSERT_LT(Add(2,3),8);//小于
}
TEST(测试名称2,字符串比较测试)
{
    std::string str = "linux";
    ASSERT_EQ(str,"linux");
    EXPECT_EQ(str,"Linux");
    ASSERT_EQ(str,"hello");
    EXPECT_EQ(str,"Hello");
}
int main(int argc,char* argv[])
{
    //单元测试框架初始化
    testing::InitGoogleTest(&argc,argv);
    //开始所有单元测试
    return RUN_ALL_TESTS();
}
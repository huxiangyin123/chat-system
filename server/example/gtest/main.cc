#include<iostream>
#include<gtest/gtest.h>

int add(int a,int b)
{
    return a+b;
}

TEST(testname,addtest)
{
    ASSERT_EQ(add(20,20),40);
    ASSERT_EQ(add(20,10),40);
}

TEST(testname,stringcomparetest)
{
    std::string str = "hello world";
    ASSERT_EQ(str,"hello world");
    ASSERT_EQ(str,"hello");
}



int main(int argc,char* argv[])
{
    //测试框架初始化
    testing::InitGoogleTest(&argc,argv);
    return RUN_ALL_TESTS();
}
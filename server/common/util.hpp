//功能:一个是生成随机16位不重复16进制的唯一id，文件读写的常用接口

#pragma once 
#include<iostream>
#include<fstream>
#include<sstream>
#include<atomic>
#include<random>
#include<iomanip>
#include "logger.hpp"

namespace hxy_im
{
    std::string uuid(){
        //生成一个由16个随机字符组成的字符串作为唯一ID
        //1.生成6个0~255之间的随机数字（1字节-转换为16进制字符） -- 生成随机12位16进制字符
        std::random_device rd; //实例化设备随机数对象--用于生成设备随机数
        std::mt19937 generator (rd());//梅根旋转算法 -- 以设备随机数为种子，生成伪随机数
        std::uniform_int_distribution<int> distribution(0,255); //限定数据范围

        std::stringstream ss;
        for(int i = 0;i<6;++i)
        {
            if(i == 2) ss<<"-";
            ss<<std::setw(2)<<std::setfill('0')<<std::hex<<distribution(generator);
        }
        ss<<"-";
        //2.通过静态变量生成一个2字节的编号数字 -- 生成4位16进制的数字字符
        static std::atomic<short> idx(0);
        auto tmp = idx.fetch_add(1);
        ss<<std::setw(4)<<std::setfill('0')<<std::hex<<tmp;
        return ss.str();
    }
    std::string vcode()
    {
        std::random_device rd; //实例化设备随机数对象--用于生成设备随机数
        std::mt19937 generator (rd());//梅根旋转算法 -- 以设备随机数为种子，生成伪随机数
        std::uniform_int_distribution<int> distribution(0,9); //限定数据范围
        std::stringstream ss;
        for(int i = 0;i<6;++i)
        {
            ss<<distribution(generator);
        }
        return ss.str();
    }

    bool readFile(const std::string& filename,std::string& body)
    {
        //读文件数据 -- 采取c++文件流通用编程
        std::ifstream ifs(filename,std::ios::binary | std::ios::in);
        if(ifs.is_open() == false)
        {
            LOG_ERROR("文件 {} 打开失败！",filename);
            return false;
        }
        ifs.seekg(0,std::ios::end); //定位到文件末尾
        size_t size = ifs.tellg(); //获取文件大小
        ifs.seekg(0,std::ios::beg); //回到文件开头
        body.resize(size);
        ifs.read(&body[0],size);
        if(ifs.good() == false)
        {
            LOG_ERROR("文件 {} 读取失败！",filename);
            ifs.close();
            return false;
        }
        ifs.close();
        return true;
    }
    bool writeFile(const std::string& filename,const std::string& body)
    {
        //将输入写入到文件当中
        std::ofstream ofs(filename,std::ios::binary | std::ios::out | std::ios::trunc);
        if(ofs.is_open() == false)
        {
            LOG_ERROR("文件 {} 打开失败！",filename);
            return false;
        }
        ofs.write(body.c_str(),body.size());
        if(ofs.good() == false)
        {
            LOG_ERROR("文件 {} 写入失败！",filename);
            ofs.close();
            return false;
        }
        ofs.close();
        return true;
    }

}
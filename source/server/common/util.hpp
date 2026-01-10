#pragma once
#include <iostream>
#include <fstream>
#include <atomic>
#include <iomanip>
#include <random>
#include <sstream>
namespace bite_im
{
    std::string uuid()
    {
        // 生成6个到255之间的随机数，转化为16进制（即12字符）
        std::random_device rd;
        std::mt19937 generator(rd());
        std::uniform_int_distribution<int> distribution(0, 255);

        std::stringstream ss;
        for (int i = 0; i < 6; i++)
        {
            if (i == 2)
                ss << "-";
            ss << std::setw(2) << std::setfill('0') << std::hex << distribution(generator);
        }
        //通过静态变量生成2自己的编号数字，转长16字节的字符串
        static std::atomic<short> idx(0);
        short tmp = idx.fetch_add(1);
        ss<<std::setw(4)<<std::setfill('0')<<std::hex<<tmp;
        return ss.str();
    }
    std::string vcode()
    {
        std::random_device rd;
        std::mt19937 generator(rd());
        std::uniform_int_distribution<int> distribution(1000, 9999);

        int ret = distribution(generator);

        return std::to_string(ret);
    }
    bool readFile(const std::string& filename, std::string& body)
    {
        std::ifstream ifs(filename, std::ios::binary|std::ios::in);
        if(ifs.is_open()==false)
        {
            LOG_ERR("{} 文件打开失败",filename);
            return false;
        }
        ifs.seekg(0, std::ios::end);
        size_t sz = ifs.tellg();
        ifs.seekg(0, std::ios::beg);
        body.resize(sz);
        ifs.read(&body[0],sz);
        if(ifs.good()==false)
        {
            LOG_ERR("{} 文件读取失败", filename);
            ifs.close();
            return false;
        }
        ifs.close();
        return true;
    }
    bool writeFile(const std::string& filename, const std::string& body)
    {
        std::ofstream ofs(filename,std::ios::binary|std::ios::trunc);
        if(ofs.is_open()==false)
        {
            LOG_ERR("{} 文件打开失败", filename);
            return false;
        }
        ofs.write(body.c_str(),body.size());
        if(ofs.good()==false)
        {
            LOG_ERR("{} 文件写入失败",filename);
            ofs.close();
            return false;
        }
        ofs.close();
        return true;
    }

}
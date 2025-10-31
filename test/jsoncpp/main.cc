#include <json/json.h>
#include <iostream>
#include <sstream>
bool Serialize(const Json::Value& val,std::string& out)
{
    //通过工厂类构建StreamWriter
    auto nsw = Json::StreamWriterBuilder().newStreamWriter();//因为工厂类在该场景中不在使用，所以构造临时对象。
    std::stringstream ss;
    int ret = nsw->write(val,&ss);
    if(ret != 0)
    {
        std::cout<<"反序列化失败";
        return false;
    }
    out = ss.str();
    return true;
}
bool UnSerialize(const std::string& str,Json::Value& val)
{
    auto crb = Json::CharReaderBuilder().newCharReader();
    std::string erro;
    bool ret = crb->parse(str.c_str(),str.c_str()+str.size(),&val,&erro);
    if(ret == false)
    {
        std::cout<<"反序列失败"<<std::endl;
        return false;
    }
    return true;
}
int main()
{
    //构建数据
    Json::Value val;
    val["姓名"] = "张三";
    val["年龄"] = 18;
    val["成绩"].append(90);
    val["成绩"].append(90.5);
    val["成绩"].append(89.5);
    
    //序列化
    std::string out;
    Serialize(val,out);
    std::cout<<out<<std::endl;
    
    //反序列化
    Json::Value root;
    UnSerialize(out,root);
    std::cout<<root["姓名"].asString()<<std::endl;
    std::cout<<root["年龄"].asInt()<<std::endl;
    for(int i=0;i<root["成绩"].size();i++)
    {
        std::cout<<root["成绩"][i]<<" ";
    }
    std::cout<<std::endl;
    return 0;
}
#include <elasticlient/client.h>
#include <json/json.h>
#include <cpr/cpr.h>
#include <iostream>
#include "../spdlog/logger.hpp"

bool Serialize(const Json::Value &val, std::string &out)
{
    // 通过工厂类构建StreamWriter
    auto nsw = Json::StreamWriterBuilder().newStreamWriter(); // 因为工厂类在该场景中不在使用，所以构造临时对象。
    std::stringstream ss;
    int ret = nsw->write(val, &ss);
    if (ret != 0)
    {
        std::cout << "反序列化失败";
        return false;
    }
    out = ss.str();
    return true;
}
bool UnSerialize(const std::string &str, Json::Value &val)
{
    auto crb = Json::CharReaderBuilder().newCharReader();
    std::string erro;
    bool ret = crb->parse(str.c_str(), str.c_str() + str.size(), &val, &erro);
    if (ret == false)
    {
        std::cout << "反序列失败" << std::endl;
        return false;
    }
    return true;
}
class ESIndex
{
public:
    ESIndex(const std::shared_ptr<elasticlient::Client> client,
            std::string name = "user",
            const std::string type = "_doc")
        : _client(client), _name(name), _type(type)
    {
        Json::Value ik;
        ik["tokenizer"] = "ik_max_word";
        Json::Value analyzer;
        analyzer["ik"] = ik;
        Json::Value analysis;
        analysis["analyzer"] = analyzer;
        Json::Value settings;
        settings["analysis"] = analysis;
        _index["settings"] = settings;
    }
    bool append(const std::string &key,
                const std::string &type = "text",
                const std::string &analyzer = "ik_max_word",
                bool enabled = true) // 添加字段
    {
        Json::Value data;
        data["type"] = type;
        data["analyzer"] = analyzer;
        data["enabled"] = enabled;
        _properties[key] = data;
        return true;
    }
    bool create()
    {
        Json::Value mappings;
        mappings["dynamic"] = true;
        mappings["properties"] = _properties;
        _index["mappings"] = mappings;
        std::string body;
        Serialize(_index, body);
        try
        {
            auto ret = _client->index(_name, _type, "", body);
            if(ret.status_code<200||ret.status_code>=300)
            {
                LOG_ERR("创建索引 {} 失败",_name);
                return -1;
            }
        }
        catch (std::exception &e)
        {
                LOG_ERR("创建索引 {} 失败:{}",_name,e.what());
                return -1;
        }
        //std::cout << _index << std::endl;
        return true;
    }

private:
    std::string _name;
    std::string _type;
    Json::Value _properties;
    Json::Value _index;
    std::shared_ptr<elasticlient::Client> _client;
};
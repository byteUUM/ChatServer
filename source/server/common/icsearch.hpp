// #include <elasticlient/client.h>
// #include <json/json.h>
// #include <cpr/cpr.h>
// #include <iostream>
// #include <vector>
// #include "logger.hpp"
// //序列化
// bool Serialize(const Json::Value &val, std::string &out)
// {
//     // 通过工厂类构建StreamWriter
//     auto nsw = Json::StreamWriterBuilder().newStreamWriter(); // 因为工厂类在该场景中不在使用，所以构造临时对象。
//     std::stringstream ss;
//     int ret = nsw->write(val, &ss);
//     if (ret != 0)
//     {
//         std::cout << "反序列化失败";
//         return false;
//     }
//     out = ss.str();
//     return true;
// }
// //反序列化
// bool UnSerialize(const std::string &str, Json::Value &val)
// {
//     auto crb = Json::CharReaderBuilder().newCharReader();
//     std::string erro;
//     bool ret = crb->parse(str.c_str(), str.c_str() + str.size(), &val, &erro);
//     if (ret == false)
//     {
//         std::cout << "反序列失败" << std::endl;
//         return false;
//     }
//     return true;
// }
// //创建索引
// class ESIndex
// {
// public:
//     ESIndex(const std::shared_ptr<elasticlient::Client> client,
//             std::string name,
//             const std::string type = "_doc")
//         : _client(client), _name(name), _type(type)
//     {
//         Json::Value ik;
//         ik["tokenizer"] = "ik_max_word";
//         Json::Value analyzer;
//         analyzer["ik"] = ik;
//         Json::Value analysis;
//         analysis["analyzer"] = analyzer;
//         Json::Value settings;
//         settings["analysis"] = analysis;
//         _index["settings"] = settings;
//     }
//     ESIndex append(const std::string &key,
//                 const std::string &type = "text",
//                 const std::string &analyzer = "ik_max_word",
//                 bool enabled = true) // 添加字段
//     {
//         Json::Value data;
//         data["type"] = type;
//         data["analyzer"] = analyzer;
//         data["enabled"] = enabled;
//         _properties[key] = data;
//         return *this;
//     }
//     bool create()
//     {
//         Json::Value mappings;
//         mappings["dynamic"] = true;
//         mappings["properties"] = _properties;
//         _index["mappings"] = mappings;
//         std::string body;
//         Serialize(_index, body);
//         try
//         {
//             auto ret = _client->index(_name, _type, "", body);
//             if(ret.status_code<200||ret.status_code>=300)
//             {
//                 LOG_ERR("创建索引 {} 失败",_name);
//                 return false;
//             }
//         }
//         catch (std::exception &e)
//         {
//                 LOG_ERR("创建索引 {} 失败:{}",_name,e.what());
//                 return false;
//         }
//         //std::cout << _index << std::endl;
//         return true;
//     }
// private:
//     std::string _name;
//     std::string _type;
//     Json::Value _properties;
//     Json::Value _index;
//     std::shared_ptr<elasticlient::Client> _client;
// };

// //插入数据
// class ESInsert
// {
// public:
//     ESInsert(const std::shared_ptr<elasticlient::Client> client,
//                 std::string name,
//                 const std::string type = "_doc")
//             : _client(client), _name(name), _type(type)
//     {}
//     template<typename T>
//     ESInsert& append(const std::string& key,const T& val)
//     {
//         _item[key] = val;
//         return *this;
//     }
//     bool insert(const std::string& id = "")
//     {
//         std::string data;
//         bool ret = Serialize(_item,data);
//         if(ret == false)
//             return false;
//         try
//         {
//             auto rsp = _client->index(_name,_type,id,data);
//             if(rsp.status_code < 200 || rsp.status_code >= 300)
//             {
//                 LOG_ERR("数据插入失败：{}",rsp.status_code);
//                 return false;
//             }
//         }
//         catch(std::exception& e)
//         {
//             LOG_ERR("数据插入失败：{}",e.what());
//             return false;
//         }
//         return true;
//     }
// private:
//     std::string _name;
//     std::string _type;
//     Json::Value _item;
//     std::shared_ptr<elasticlient::Client> _client;
// };

// //删除数据
// class ESRemove
// {
// public:
//     ESRemove(const std::shared_ptr<elasticlient::Client> client,
//                     std::string name,
//                     const std::string type = "_doc")
//                 : _client(client), _name(name), _type(type)
//     {}
//     bool remove(std::string id)
//     {
//         try
//         {
//             auto rsp = _client->remove(_name,_type,id);
//             if(rsp.status_code < 200 || rsp.status_code >= 300)
//             {
//                 LOG_ERR("数据删除失败：{}",rsp.status_code);
//                 return false;
//             }
//         }
//         catch(std::exception& e)
//         {
//             LOG_ERR("数据删除失败：{}",e.what());
//             return false;
//         }
//         return true;
//     }
// private:
//     std::string _name;
//     std::string _type;
//     std::shared_ptr<elasticlient::Client> _client;
// };

// //查询数据
// class ESSearch
// {
// public:
//     ESSearch(const std::shared_ptr<elasticlient::Client> client,
//                     std::string name,
//                     const std::string type = "_doc")
//                 : _client(client), _name(name), _type(type)
//     {}
//     ESSearch& append_must_not_terms(const std::string& key,const std::vector<std::string>& data)
//     {
//         Json::Value mnt;
//         for(auto x:data)
//             mnt[key].append(x);
//         Json::Value terms;
//         terms["terms"] = mnt;
//         _must_not.append(terms);
//         return *this;
//     }
//     ESSearch& append_must_terms(const std::string& key,const std::string& val)
//     {
//         Json::Value mt;
//         mt[key]=val;
//         Json::Value terms;
//         terms["terms"] = mt;
//         _must.append(terms);
//         return *this;
//     }
//     ESSearch& append_must_match(const std::string& key,const std::string& val)
//     {
//         Json::Value mm;
//         mm[key] = val;
//         Json::Value match;
//         match["match"] = mm;
//         _must.append(match);
//         return *this;
//     }
//     ESSearch& append_should_match(const std::string& key,const std::string& val)
//     {
//         Json::Value sm;
//         sm[key] = val;
//         Json::Value match;
//         match["match"] = sm;
//         _should.append(match);
//         return *this;
//     }
//     Json::Value search()
//     {
//         Json::Value data;
//         if(!_must_not.empty()) data["must_not"] = _must_not;
//         if(!_must.empty()) data["must"] = _must;
//         if(!_should.empty()) data["should"] = _should;
//         Json::Value bl;
//         bl["bool"] = data;
//         Json::Value query;
//         query["query"] = bl;
//         std::string body;
//         bool ret = Serialize(query,body);
//         if(ret==false)
//         {
//             LOG_ERR("序列化失败");
//             return Json::Value();
//         }
//         cpr::Response rsp;
//         try
//         {
//             rsp = _client->search(_name,_type,body);
//             if(rsp.status_code<200||rsp.status_code>=300)
//             {
//                 LOG_ERR("搜索失败：{}",rsp.status_code);
//                 return Json::Value();
//             }
//         }
//         catch(std::exception& e)
//         {
//             LOG_ERR("搜索失败：{}",e.what());
//             return Json::Value();
//         }
//         Json::Value val;
//         ret = UnSerialize(rsp.text,val);
//         if(ret == false)
//         {
//             LOG_ERR("反序列化失败");
//             return Json::Value();
//         }
//         return val["hits"]["hits"];
//     }
// private:
//     std::string _name;
//     std::string _type;
//     Json::Value _must_not;
//     Json::Value _must;
//     Json::Value _should;
//     std::shared_ptr<elasticlient::Client> _client;
// };
#pragma once
#include <elasticlient/client.h>
#include <cpr/cpr.h>
#include <json/json.h>
#include <iostream>
#include <memory>
#include "logger.hpp"


namespace bite_im{
bool Serialize(const Json::Value &val, std::string &dst)
{
    //先定义Json::StreamWriter 工厂类 Json::StreamWriterBuilder 
    Json::StreamWriterBuilder swb;
    swb.settings_["emitUTF8"] = true;
    std::unique_ptr<Json::StreamWriter> sw(swb.newStreamWriter());
    //通过Json::StreamWriter中的write接口进行序列化
    std::stringstream ss;
    int ret = sw->write(val, &ss);
    if (ret != 0) {
        std::cout << "Json反序列化失败！\n";
        return false;
    }
    dst = ss.str();
    return true;
}
bool UnSerialize(const std::string &src, Json::Value &val)
{
    Json::CharReaderBuilder crb;
    std::unique_ptr<Json::CharReader> cr(crb.newCharReader());
    std::string err;
    bool ret = cr->parse(src.c_str(), src.c_str() + src.size(), &val, &err);
    if (ret == false) {
        std::cout << "json反序列化失败: " << err << std::endl;
        return false;
    }
    return true;
}

class ESIndex {
    public:
        ESIndex(std::shared_ptr<elasticlient::Client> &client, 
            const std::string &name, 
            const std::string &type = "_doc"):
            _name(name), _type(type), _client(client) {
            Json::Value analysis;
            Json::Value analyzer;
            Json::Value ik;
            Json::Value tokenizer;
            tokenizer["tokenizer"] = "ik_max_word";
            ik["ik"] = tokenizer;
            analyzer["analyzer"] = ik;
            analysis["analysis"] = analyzer;
            _index["settings"] = analysis;
        }
        ESIndex& append(const std::string &key, 
            const std::string &type = "text", 
            const std::string &analyzer = "ik_max_word", 
            bool enabled = true) {
            Json::Value fields;
            fields["type"] = type;
            fields["analyzer"] = analyzer;
            if (enabled == false ) fields["enabled"] = enabled;
            _properties[key] = fields;
            return *this;
        }
        bool create(const std::string &index_id = "default_index_id") {
            Json::Value mappings;
            mappings["dynamic"] = true;
            mappings["properties"] = _properties;
            _index["mappings"] = mappings;

            std::string body;
            bool ret = Serialize(_index, body);
            if (ret == false) {
                LOG_ERR("索引序列化失败！");
                return false;
            }
            LOG_DEBUG("{}", body);
            //2. 发起搜索请求
            try {
                auto rsp = _client->index(_name, _type, index_id, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300) {
                    LOG_ERR("创建ES索引 {} 失败，响应状态码异常: {}", _name, rsp.status_code);
                    return false;
                }
            } catch(std::exception &e) {
                LOG_ERR("创建ES索引 {} 失败: {}", _name, e.what());
                return false;
            }
            return true;
        }
    private:
        std::string _name;
        std::string _type;
        Json::Value _properties;
        Json::Value _index;
        std::shared_ptr<elasticlient::Client> _client;
};

class ESInsert {
    public:
        ESInsert(std::shared_ptr<elasticlient::Client> &client, 
            const std::string &name, 
            const std::string &type = "_doc"):
            _name(name), _type(type), _client(client){}
        template<typename T>
        ESInsert &append(const std::string &key, const T &val){
            _item[key] = val;
            return *this;
        }
        bool insert(const std::string id = "") {
            std::string body;
            bool ret = Serialize(_item, body);
            if (ret == false) {
                LOG_ERR("索引序列化失败！");
                return false;
            }
            LOG_DEBUG("{}", body);
            //2. 发起搜索请求
            try {
                auto rsp = _client->index(_name, _type, id, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300) {
                    LOG_ERR("新增数据 {} 失败，响应状态码异常: {}", body, rsp.status_code);
                    return false;
                }
            } catch(std::exception &e) {
                LOG_ERR("新增数据 {} 失败: {}", body, e.what());
                return false;
            }
            return true;
        }
    private:
        std::string _name;
        std::string _type;
        Json::Value _item;
        std::shared_ptr<elasticlient::Client> _client;
};

class ESRemove {
    public:
        ESRemove(std::shared_ptr<elasticlient::Client> &client, 
            const std::string &name, 
            const std::string &type = "_doc"):
            _name(name), _type(type), _client(client){}
        bool remove(const std::string &id) {
            try {
                auto rsp = _client->remove(_name, _type, id);
                if (rsp.status_code < 200 || rsp.status_code >= 300) {
                    LOG_ERR("删除数据 {} 失败，响应状态码异常: {}", id, rsp.status_code);
                    return false;
                }
            } catch(std::exception &e) {
                LOG_ERR("删除数据 {} 失败: {}", id, e.what());
                return false;
            }
            return true;
        }
    private:
        std::string _name;
        std::string _type;
        std::shared_ptr<elasticlient::Client> _client;
};

class ESSearch {
    public:
        ESSearch(std::shared_ptr<elasticlient::Client> &client, 
            const std::string &name, 
            const std::string &type = "_doc"):
            _name(name), _type(type), _client(client){}
        ESSearch& append_must_not_terms(const std::string &key, const std::vector<std::string> &vals) {
            Json::Value fields;
            for (const auto& val : vals){
                fields[key].append(val);
            }
            Json::Value terms;
            terms["terms"] = fields;
            _must_not.append(terms);
            return *this;
        }
        ESSearch& append_should_match(const std::string &key, const std::string &val) {
            Json::Value field;
            field[key] = val;
            Json::Value match;
            match["match"] = field;
            _should.append(match);
            return *this;
        }
        ESSearch& append_must_term(const std::string &key, const std::string &val) {
            Json::Value field;
            field[key] = val;
            Json::Value term;
            term["term"] = field;
            _must.append(term);
            return *this;
        }
        ESSearch& append_must_match(const std::string &key, const std::string &val){
            Json::Value field;
            field[key] = val;
            Json::Value match;
            match["match"] = field;
            _must.append(match);
            return *this;
        }
        Json::Value search(){
            Json::Value cond;
            if (_must_not.empty() == false) cond["must_not"] = _must_not;
            if (_should.empty() == false) cond["should"] = _should;
            if (_must.empty() == false) cond["must"] = _must;
            Json::Value query;
            query["bool"] = cond;
            Json::Value root;
            root["query"] = query;

            std::string body;
            bool ret = Serialize(root, body);
            if (ret == false) {
                LOG_ERR("索引序列化失败！");
                return Json::Value();
            }
            LOG_DEBUG("{}", body);
            //2. 发起搜索请求
            cpr::Response rsp;
            try {
                rsp = _client->search(_name, _type, body);
                if (rsp.status_code < 200 || rsp.status_code >= 300) {
                    LOG_ERR("检索数据 {} 失败，响应状态码异常: {}", body, rsp.status_code);
                    return Json::Value();
                }
            } catch(std::exception &e) {
                LOG_ERR("检索数据 {} 失败: {}", body, e.what());
                return Json::Value();
            }
            //3. 需要对响应正文进行反序列化
            LOG_DEBUG("检索响应正文: [{}]", rsp.text);
            Json::Value json_res;
            ret = UnSerialize(rsp.text, json_res);
            if (ret == false) {
                LOG_ERR("检索数据 {} 结果反序列化失败", rsp.text);
                return Json::Value();
            }
            return json_res["hits"]["hits"];
        }
    private:
        std::string _name;
        std::string _type;
        Json::Value _must_not;
        Json::Value _should;
        Json::Value _must;
        std::shared_ptr<elasticlient::Client> _client;
};
}
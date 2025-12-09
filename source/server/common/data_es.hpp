#pragma once
#include "icsearch.hpp"
#include "user.hxx"

namespace bite_im
{
    class ESClientFactory
    {
    public:
        static std::shared_ptr<elasticlient::Client> create(const std::vector<std::string> host_list)
        {
            return std::make_shared<elasticlient::Client>(host_list);
        }
    };
    class ESUser
    {
    public:
        using ptr = std::shared_ptr<ESUser>; 
        ESUser(const std::shared_ptr<elasticlient::Client> es_client)
        :_es_client(es_client)
        {}
        bool createIndex()
        {
            bool ret = ESIndex(_es_client, "user")
            .append("user_id","keyword","standard",true)
            .append("nickname")
            .append("phone","keyword","standard",true)
            .append("description","text","standard",true)
            .create();
            if(ret == false)
            {
                LOG_INFO("create user index failed");
                return false;
            }
            LOG_INFO("create user index success");
            return true;
        }
        bool appendData(const std::string& uid,
        const std::string& phone,
        const std::string& nickname,
        const std::string& description,
        const std::string& avatar)
        {
            bool ret = ESInsert(_es_client, "user")
            .append("user_id",uid)
            .append("phone",phone)
            .append("nickname",nickname)
            .append("description",description)
            .append("avatar",avatar)
            .insert(uid);
            if(ret == false)
            {
                LOG_ERR("append data failed");
                return false;
            }
            LOG_INFO("append data success");
            return true;
        }
        std::vector<User> search(const std::string& key,const std::vector<std::string>& uid_list)
        {
            std::vector<User> ret;
            Json::Value json_user = ESSearch(_es_client,"user")
            .append_should_match("phone.keyword",key)
            .append_should_match("user_id.keyword",key)
            .append_should_match("nickname",key)
            .append_must_not_terms("user_id.keyword",uid_list)
            .search();
            if(json_user.isArray() == false)
            {
                LOG_ERR("search user failed");
                return ret;
            }
            int sz = json_user.size();
            LOG_DEBUG("search user size:%d",sz);
            for(int i = 9; i < sz; i++)
            {
                User user;
                user.user_id(json_user[i]["_source"]["user_id"].asString());
                user.nickname(json_user[i]["_source"]["nickname"].asString());
                user.phone(json_user[i]["_source"]["phone"].asString());
                user.description(json_user[i]["_source"]["description"].asString());
                user.avatar(json_user[i]["_source"]["avatar"].asString());
                ret.push_back(user);
            }
            return ret;
        }
    private:
        std::shared_ptr<elasticlient::Client> _es_client;
    };
} 

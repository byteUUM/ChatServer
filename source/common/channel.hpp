#pragma once
#include <brpc/channel.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <mutex>
#include "logger.hpp"

// 封装单个服务的信道类管理
class ServiceChannel
{
public:
    using ChannelPtr = std::shared_ptr<brpc::Channel>;
    using ptr = std::shared_ptr<ServiceChannel>;
    ServiceChannel(const std::string &name)
        : _server_name(name), _index(0)
    {
    }

    void append(const std::string &host) // 服务上线
    {
        std::unique_lock lock(_mutex);
        ChannelPtr clptr = std::make_shared<brpc::Channel>();
        brpc::ChannelOptions options;
        options.connect_timeout_ms = -1;
        options.timeout_ms = -1;
        options.max_retry = 3;
        options.protocol = "baidu_std";
        int ret = clptr->Init(host.c_str(), &options);
        if (ret == -1)
        {
            LOG_ERR("初始化{}-{}信道失败", host, _server_name);
            return;
        }
        _channels.push_back(clptr);
        _hosts.insert(make_pair(host, clptr));
    }
    void remove(const std::string &host) // 服务下线
    {
        std::unique_lock lock(_mutex);
        auto ret = _hosts.find(host);
        if (ret == _hosts.end())
        {
            LOG_ERR("{}-{}服务不存在", host, _server_name);
            return;
        }
        for (auto it = _channels.begin(); it != _channels.end(); it++)
        {
            if (*it == _hosts[host])
            {
                _channels.erase(it);
                break;
            }
        }
        _hosts.erase(host);
    }
    ChannelPtr choose() // 服务获取
    {
        std::unique_lock lock(_mutex);
        if (_channels.size() == 0)
        {
            LOG_INFO("当前没有提供 {} 服务的节点", _server_name);
            return ChannelPtr();
        }
        int32_t index = _index;
        _index = ++_index % _channels.size();
        return _channels[index];
    }

private:
    std::mutex _mutex;
    int32_t _index;           // 轮询计数
    std::string _server_name; // 服务名称
    std::vector<ChannelPtr> _channels;
    std::unordered_map<std::string, ChannelPtr> _hosts; // 主机地址与信道关系
};
class ServiceManage
{
public:
    using ptr = std::shared_ptr<ServiceManage>;
    ServiceChannel::ChannelPtr choose(const std::string &service_name)
    {
        std::unique_lock lock(_mutex);
        if (_services.find(service_name) == _services.end())
        {
            LOG_INFO("当前没有{}服务的节点", service_name);
            return ServiceChannel::ChannelPtr();
        }
        return _services[service_name]->choose();
    }
    void declard(const std::string &service_name)
    {
        std::unique_lock lock(_mutex);
        _follow_services.insert(service_name);
    }
    // 服务上线处理
    void onServiceOnline(const std::string &service_instance, const std::string &host)
    {
        std::string service_name = getServiceName(service_instance);
        std::unique_lock lock(_mutex);
        if (_follow_services.find(service_name) != _follow_services.end())
        {
            LOG_INFO("{} 此服务不关心", service_name);
            return;
        }
        if (_services.find(service_name) == _services.end())
        {
            ServiceChannel::ptr sc(std::make_shared<ServiceChannel>(service_name));
            sc->append(host);
            _services.insert(make_pair(service_name, sc));
        }
        else
        {
            ServiceChannel::ptr sc = _services[service_name];
            sc->append(host);
        }
        LOG_INFO("{}-{} 服务节点已上线", service_name, host);
    }
    // 服务下线处理
    void onServiceOffline(const std::string &service_instance, const std::string &host)
    {
        std::string service_name = getServiceName(service_instance);
        std::unique_lock lock(_mutex);
        if (_services.find(service_name) == _services.end())
        {
            LOG_WARN("{} 该服务不存在",host);
            return;
        }
        ServiceChannel::ptr sc = _services[service_name];
        sc->remove(host);
        LOG_INFO("{}-{} 服务节点已删除",service_name,host);
    }
    std::string getServiceName(const std::string &service_instance)
    {
        auto pos = service_instance.find_last_of('/');
        if (pos == std::string::npos)
            return service_instance;
        return service_instance.substr(0, pos);
    }
private:
    std::mutex _mutex;
    std::unordered_set<std::string> _follow_services;
    std::unordered_map<std::string, ServiceChannel::ptr> _services;
};



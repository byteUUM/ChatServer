#include <elasticlient/client.h>
#include <cpr/cpr.h>
#include <iostream>
int main()
{
    elasticlient::Client client({"http://127.0.0.1:9200"});
    try{
        //注意需要再9200后加/或在user前面加/，要不然会成为无效的URI
        auto ret = client.search("/user", "_doc", "{\"query\": { \"match_all\":{} }}");
        std::cout<<ret.status_code<<std::endl;
        std::cout<<ret.text<<std::endl;
    }catch(std::exception& ex){
        std::cout<<"请求失败："<<ex.what()<<std::endl;
        return -1;
    }
    return 0;
}

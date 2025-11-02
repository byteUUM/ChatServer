#include "icsearch.hpp"
#include <gflags/gflags.h>

int main(int argc,char* argv[])
{
    google::ParseCommandLineFlags(&argc,&argv,true);
    std::shared_ptr<elasticlient::Client> client(new elasticlient::Client({"http://127.0.0.1:9200/"}));
    ESIndex esi(client,"user","_doc");
    esi.append("姓名");
    esi.append("年龄","text","standard",false);
    esi.append("手机号");
    esi.create();
    return 0;
}
#include "httplib.h"
#include <iostream>
int main()
{
    httplib::Server server;
    server.Get("/byte",[](const httplib::Request& req,httplib::Response& rsp){
        std::cout<<req.method<<std::endl;
        std::cout<<req.path<<std::endl;
        for(auto x:req.headers)
        {
            std::cout<<x.first<<":"<<x.second<<std::endl;
        }
        std::string body = "<html><body><h1>hello httplib</h1></body></html>";
        rsp.set_content(body,"text/html");
        rsp.status = 200;
    });
    server.listen("0.0.0.0",8585);
    return 0;
}
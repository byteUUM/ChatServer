#pragma once
#include <string>
#include <cstddef>
#include <odb/nullable.hxx>
#include <odb/core.hxx>

namespace bite_im
{
    #pragma db object table("user")
    class User
    {
    public:
        User(){}
        User(const std::string& uid,const std::string& nickname,const std::string& password)
            :_user_id(uid),
            _nickname(nickname),
            _password(password){}
        User(const std::string& uid,const std::string& phone)
            :_user_id(uid),
            _nickname(uid),
            _phone(phone)
        {}
        std::string user_id(){return _user_id;}
        void user_id(std::string val){_user_id = val;}

        odb::nullable<std::string> nickname(){return _nickname;}
        void nickname(std::string val){_nickname = val;}

        odb::nullable<std::string> description(){return _description;}
        void description(std::string val){_description = val;}

        odb::nullable<std::string> phone(){return _phone;}
        void phone(std::string val){_phone = val;}

        odb::nullable<std::string> password(){return _password;}
        void password(std::string val){_password = val;}

        odb::nullable<std::string> avatar(){return _avatar;}
        void avatar(std::string val){_avatar = val;}

    private:
        friend class odb::access;
        #pragma db id auto 
        unsigned long _id;

        #pragma db type("varchar(64)") index unique
        std::string _user_id;

        #pragma db type("varchar(64)") index unique
        odb::nullable<std::string> _nickname;

        odb::nullable<std::string> _description;

        #pragma db type("varchar(64)")
        odb::nullable<std::string> _phone;

        #pragma db type("varchar(64)") index unique
        odb::nullable<std::string> _password;

        #pragma db type("varchar(64)")
        odb::nullable<std::string> _avatar;
    };
}
//odb -d mysql --generate-query --generate-schema --profile boost/date-time /home/qsy/ChatServer/source/server/odb/user.hxx
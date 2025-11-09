#include <cstddef> // std::size_t
#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/nullable.hxx>
#include <odb/core.hxx>
#pragma db object table("person")
class Person
{
public:
private:
    friend class odb::access;//ODB需要访问私有成员，所以需要做友元声明
    #pragma db id auto
    unsigned int _id;

    #pragma db column("user_age") default(18)
    unsigned short _age;

    #pragma db not_null
    std::string _name;

    #pragma db unique type("varchar(20)")
    std::string _phone;
};

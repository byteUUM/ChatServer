#pragma once
#include <string>
#include <cstddef> // std::size_t
#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/nullable.hxx>
#include <odb/core.hxx>

class Student
{
private:
    unsigned long _id; 
    std::string _sn;
    std::string _name;
    unsigned short _age;
    unsigned long _classes_id;
};
class Classes
{
private:
    unsigned long _id;
    std::string _name;
};

#pragma db view object(Student)\
                object(Classes classes:Student._classes_id == Classes._id)\
                query((?))
struct classes_student
{
    #pragma db column(Student::_id)
    unsigned long _id;
    #pragma db column(Student::_sn)
    std::string _sn;
    #pragma db column(Student::_name)
    std::string _name;
    #pragma db column(Student::_age)
    unsigned short _age;
    #pragma db column(Classes::_name)
    std::string _classes_name;
};

#pragma db view query("select name from Student "+ (?))
struct all_name
{
    std::string _name;
};

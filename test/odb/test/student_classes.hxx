#pragma once
#include <string>
#include <cstddef> // std::size_t
#include <boost/date_time/posix_time/posix_time.hpp>
#include <odb/nullable.hxx>
#include <odb/core.hxx>

#pragma db object
class Student
{
public:
    Student(unsigned long sn, std::string name,
            unsigned short age, unsigned long classes_id)
        : _sn(sn), _name(name), _age(age), _classes_id(classes_id)
    {
    }
    Student(){};
    void sn(unsigned long num) { _sn = num; }
    unsigned long sn() { return _sn; }
    void name(std::string num) { _name = num; }
    std::string name() { return _name; }
    void age(unsigned short num) { _age = num; }
    unsigned short age() { return _age ? (*_age) : 0; }
    void classes_id(unsigned long num) { _classes_id = num; }
    unsigned long classes_id() { return _classes_id; }

private:
    friend class odb::access;
#pragma db id auto
    unsigned long _id;
#pragma db unique
    unsigned long _sn;
    std::string _name;
#pragma db null
    odb::nullable<unsigned short> _age;
#pragma db index
    unsigned long _classes_id;
};

#pragma db object
class Classes
{
public:
    Classes(std::string &name)
        : _name(name)
    {
    }

private:
    friend class odb::access;
#pragma db id auto
    unsigned long _id;
    std::string _name;
};

#pragma db view object(Student)                                      \
    object(Classes = classes : Student::_classes_id == classes::_id) \
        query((?))
struct classes_student
{
#pragma db column(Student::_id)
    unsigned long id;
#pragma db column(Student::_sn)
    unsigned long sn;
#pragma db column(Student::_name)
    std::string name;
#pragma db column(Student::_age)
    unsigned short age;
#pragma db column(classes::_name)
    std::string classes_name;
};

#pragma db view query("select name from Student " + (?))
struct all_name
{
    std::string _name;
};
// odb -d mysql --generate-query --generate-schema --profile boost/date-time student_classes.hxx

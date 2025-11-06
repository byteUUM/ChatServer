#include <gflags/gflags.h>
#include <odb/database.hxx>
#include <odb/mysql/database.hxx>
#include "student_classes.hxx"
#include "student_classes-odb.hxx"

DEFINE_string(host, "127.0.0.1", "主机号");
DEFINE_uint32(port, 0, "端口号");
DEFINE_string(db, "qsy_test", "mysql数据库名");
DEFINE_string(user, "root", "mysql用户名");
DEFINE_string(pswd, "I5sLBKpqjGjPIeZi", "mysql用户密码");
DEFINE_string(cset, "utf8", "mysql客户端字符集");
DEFINE_int32(max_pool, 3, "最大的连接池数");

void insert_student(odb::mysql::database &db)
{
    try
    {
        odb::transaction trans(db.begin());
        Student s1(1, "张三", 18, 215);
        Student s2(2, "李四", 19, 215);
        Student s3(3, "王五", 17, 215);
        Student s4(4, "赵六", 21, 216);
        Student s5(5, "田七", 20, 216);
        Student s6(6, "孙八", 16, 216);
        Student s7(7, "罗九", 26, 216);
        db.persist(s1);
        db.persist(s2);
        db.persist(s3);
        db.persist(s4);
        db.persist(s5);
        db.persist(s6);
        db.persist(s7);
        trans.commit();
    }
    catch (std::exception &e)
    {
        std::cout << "数据插入失败：" << e.what() << std::endl;
    }
}
Student select_student(odb::mysql::database &db)
{
    Student ret;
    try
    {
        odb::transaction trans(db.begin());
        typedef odb::query<Student> query;
        typedef odb::result<Student> result;
        result r(db.query<Student>(query::name == "张三"));
        if(r.size()!=1)
        {
            std::cout<<"查询失败"<<std::endl;
            return Student();
        }
        ret = *r.begin();
        trans.commit();
    }
    catch(const std::exception& e)
    {
        std::cerr << "查询失败" <<e.what() << '\n';
    }
    return ret;
}

void updata_student(odb::mysql::database &db,Student& stu)
{
    try
    {
        odb::transaction trans(db.begin());
        db.update(stu);
        trans.commit();
    }
    catch(const std::exception& e)
    {
        std::cerr << "更新失败：" <<e.what() << '\n';
    }
}

int main(int argc, char *argv[])
{
    google::ParseCommandLineFlags(&argc, &argv, true);

    // 创建连接池构建配置对象
    std::unique_ptr<odb::mysql::connection_pool_factory> cpf(
        new odb::mysql::connection_pool_factory(FLAGS_max_pool, 0));
    // 创建数据操作对象
    odb::mysql::database db(FLAGS_user, FLAGS_pswd, FLAGS_db,
                            FLAGS_host, FLAGS_port, "",
                            FLAGS_cset, 0, std::move(cpf));
    //insert_student(db);
    //insert_classe(db);
    Student stu = select_student(db);
    stu.age(5);
    updata_student(db,stu);
    return 0;
}

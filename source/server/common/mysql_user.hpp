#include "user.hxx"
#include "user-odb.hxx"
#include "mysql.hpp"
namespace bite_im
{
    class UserTableBuild
    {
    public:
    private:
    };
    class UserTable
    {
    public:
        using ptr = std::shared_ptr<UserTable>;
        UserTable(const std::shared_ptr<odb::core::database>& db)
        :_db(db){}
        bool insert(const std::shared_ptr<User>& user)
        {
            try{
                odb::transaction trans(_db->begin());
                _db->persist(*user);
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("用户信息添加失败 {}:{}",user->user_id(),e.what());
                return false;
            }
            return true;
        }
        bool update(const std::shared_ptr<User>& user)
        {
            try{
                odb::transaction trans(_db->begin());
                _db->update(*user);
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("用户信息更新失败 {}:{}",user->user_id(),e.what());
                return false;
            }
            return true;
        }
        std::shared_ptr<User> select_by_id(const std::string& user_id)
        {
            std::shared_ptr<User> res;
            try{
                odb::transaction trans(_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::user_id == user_id));
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("id 查询用户信息失败 {}:{}",user_id,e.what());
                return nullptr;
            }
            return res;
        }
        std::shared_ptr<User> select_by_nickname(const std::string& nickname)
        {
            std::shared_ptr<User> res;
            try{
                odb::transaction trans(_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::nickname == nickname));
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("nickname 查询用户信息失败 {}:{}",nickname,e.what());
                return nullptr;
            }
            return res;
        }
        std::shared_ptr<User> select_by_phone(const std::string& phone)
        {
            std::shared_ptr<User> res;
            try{
                odb::transaction trans(_db->begin());
                typedef odb::query<User> query;
                typedef odb::result<User> result;
                res.reset(_db->query_one<User>(query::phone == phone));
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("电话 查询用户信息失败 {}:{}",phone,e.what());
                return nullptr;
            }
            return res;
        }
        std::vector<User> select_multi_users(const std::vector<std::string>& id_list)
        {
            std::vector<User> res;
            try{
                odb::transaction trans(_db->begin());
                //select * from user where user_id in (i1)
                typedef odb::query<User> query;
                typedef odb::result<User> result;

                std::stringstream ss;
                ss<<"user_id in (";
                for(int i=0;i<id_list.size();i++)
                    ss<<"'"<<id_list[i]<<"',";
                std::string str = ss.str();
                str.pop_back();
                str+=")";
                result r(_db->query<User>(str));
                for(result::iterator it(r.begin()); it != r.end(); ++it)
                {
                    res.push_back(*it);
                }
                trans.commit();
            }
            catch(const std::exception& e)
            {
                LOG_ERR("查询用户信息失败:{}",e.what());
                return {};
            }
            return res;
        }

    private:
        std::shared_ptr<odb::core::database> _db;
    };
}
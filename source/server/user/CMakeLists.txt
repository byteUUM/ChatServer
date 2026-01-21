# # 1. 添加cmake版本说明
# cmake_minimum_required(VERSION 3.1.3)
# # 2. 声明工程名称
# project(user_server)

# set(target "user_server")

# set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -pthread")  # 添加-pthread

# # 3. 检测并生成proto代码框架
# set(proto_path ${CMAKE_CURRENT_SOURCE_DIR}/../proto)
# set(proto_files base.proto user.proto file.proto)
# set(proto_h  "")
# set(proto_cc  "")
# set(proto_srcs "")
# foreach(proto_file ${proto_files})
#     string(REPLACE  ".proto" ".pb.cc" proto_cc ${proto_file})
#     string(REPLACE  ".proto" ".pb.h"  proto_h ${proto_file})
#     if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${proto_cc})
#         add_custom_command(
#             PRE_BUILD 
#             COMMAND protoc
#             ARGS --cpp_out=${CMAKE_CURRENT_BINARY_DIR} -I ${proto_path} --experimental_allow_proto3_optional ${proto_path}/${proto_file}
#             DEPENDS ${proto_path}/${proto_file}
#             OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
#             COMMENT "生成proto框架代码文件:" ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
#         )
#     endif()
#     list(APPEND proto_srcs ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc})
# endforeach()

# # 4. 检测并生成odb代码框架
# set(odb_path ${CMAKE_CURRENT_SOURCE_DIR}/../odb)
# set(odb_files user.hxx)
# set(odb_hxx  "")
# set(odb_cxx  "")
# set(odb_srcs "")
# foreach(odb_file ${odb_files})
#     string(REPLACE  ".hxx" "-odb.hxx" odb_hxx ${odb_file})
#     string(REPLACE  ".hxx" "-odb.cxx" odb_cxx ${odb_file})
#     if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${odb_cxx})
#         add_custom_command(
#             PRE_BUILD
#             COMMAND odb
#             ARGS -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time ${odb_path}/${odb_file}
#             DEPENDS ${odb_path}/${odb_file}
#             OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
#             COMMENT "生成ODB框架代码文件:" ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
#         )
#     endif()
#     list(APPEND odb_srcs ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx})
# endforeach()

# # 5. 获取源码目录下的所有源文件
# set(src_files "")
# aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/source src_files)

# # 6. 声明目标及依赖
# add_executable(${target} ${src_files} ${proto_srcs} ${odb_srcs})

# # 7. 设置头文件默认搜索路径
# # 添加brpc头文件路径
# include_directories(/usr/include/brpc)
# include_directories(/usr/local/include/brpc)
# include_directories(${CMAKE_CURRENT_BINARY_DIR})
# include_directories(${CMAKE_CURRENT_SOURCE_DIR})
# include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../odb)
# include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../common)
# include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../third/include)
# include_directories(/usr/include/jsoncpp)

# # 8. 设置需要链接的库 - 修复链接顺序和方式
# target_link_libraries(${target}
#     gflags
#     spdlog
#     fmt
#     brpc
#     ssl
#     crypto
#     /usr/local/lib/libprotobuf.so.32
#     leveldb
#     etcd-cpp-api
#     cpprest
#     curl
#     odb-mysql
#     odb
#     odb-boost
#     /usr/local/lib/libcore.a
#     cpr
#     elasticlient
#     hiredis
#     redis++
#     pthread  # 添加pthread库
#     /usr/lib/x86_64-linux-gnu/libjsoncpp.so.25
# )

# set(test_client "user_client")
# set(test_files "")
# aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/test test_files)
# add_executable(${test_client} ${test_files} ${proto_srcs})

# # 测试程序的链接库
# target_link_libraries(${test_client}
#     pthread
#     gtest
#     gflags
#     spdlog
#     fmt
#     brpc
#     ssl
#     crypto
#     /usr/local/lib/libprotobuf.so.32
#     leveldb
#     etcd-cpp-api
#     cpprest
#     curl
#     /usr/lib/x86_64-linux-gnu/libjsoncpp.so.25
# )

# # 9. 设置安装路径
# INSTALL(TARGETS ${target} ${test_client} RUNTIME DESTINATION bin)
#1.添加CMake版本说明
cmake_minimum_required(VERSION 3.1.3)

#2.声明工程名称
project(user_server)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g")

set(target "user_server")
set(test "user_client")

#3.检测并生成proto代码框架
    #1.添加所需的代码文件名
set(proto_path ${CMAKE_CURRENT_SOURCE_DIR}/../proto)
set(proto_files base.proto user.proto file.proto)
    #2.检测框架代码是否已经生成
set(proto_h  "")
set(proto_cc  "")
set(proto_srcs "")
foreach(proto_file ${proto_files})
    #3.如果没有生成，则生成
    string(REPLACE  ".proto" ".pb.cc" proto_cc ${proto_file})
    string(REPLACE  ".proto" ".pb.h"  proto_h ${proto_file})
    if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${proto_cc})
        add_custom_command(
            PRE_BUILD 
            COMMAND protoc
            ARGS --cpp_out=${CMAKE_CURRENT_BINARY_DIR} -I ${proto_path} ${proto_path}/${proto_file}
            DEPENDS ${proto_path}/${proto_file}
            OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
            COMMENT "生成proto框架代码文件:" ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
        )
    endif()
    #4.将生成的所有框架代码源文件保存起来
    list(APPEND proto_srcs ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc})
endforeach()

#3.检测并生成odb代码框架
    #1.添加所需的代码文件名
set(odb_path ${CMAKE_CURRENT_SOURCE_DIR}/../odb)
set(odb_files user.hxx)
    #2.检测框架代码是否已经生成
set(odb_hxx  "")
set(odb_cxx  "")
set(odb_srcs "")
foreach(odb_file ${odb_files})
    #3.如果没有生成，则生成
    string(REPLACE  ".hxx" "-odb.hxx" odb_hxx ${odb_file})
    string(REPLACE  ".hxx" "-odb.cxx" odb_cxx ${odb_file})
    if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${odb_cxx})
        add_custom_command(
            PRE_BUILD
            COMMAND odb
            ARGS -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time ${odb_path}/${odb_file}
            DEPENDS ${odb_path}/${odb_file}
            OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
            COMMENT "生成ODB框架代码文件:" ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
        )
    endif()
    #4.将生成的所有框架代码源文件保存起来
    list(APPEND odb_srcs ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx})
endforeach()

#4.获取源码目录下的所有源文件
set(src_files "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/source src_files)



#5.声明目标及依赖
add_executable(${target} ${src_files} ${proto_srcs} ${odb_srcs})


#6.设置头文件默认搜索路径
include_directories(${CMAKE_CURRENT_BINARY_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../odb)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../common)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../third)

#7.设置需要链接的库
target_link_libraries(${target}  -lhiredis -lredis++ -lodb-mysql -lodb -lcpr -lelasticlient  -pthread -lgtest -lgflags -lspdlog -lfmt -lbrpc -lssl -lcrypto /usr/local/lib/libprotobuf.so.32 -lleveldb -letcd-cpp-api -lcpprest -lcurl -I/usr/local/jsoncpp-1.8.4/include -L/usr/local/jsoncpp-1.8.4/lib -ljsoncpp)


set(test_files "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/test test_files)
add_executable(${test} ${test_files} ${proto_srcs})
target_link_libraries(${test} -lgtest -lfmt -lbrpc -lgflags 
        -lssl -lcrypto -lleveldb -lpthread /usr/local/lib/libprotobuf.so.32
        -letcd-cpp-api -lcpprest -lcurl -lev -lamqpcpp)

#8.设置安装路径
INSTALL(TARGETS ${target} ${test} RUNTIME DESTINATION bin)
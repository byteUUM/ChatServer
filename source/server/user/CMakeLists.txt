#1.添加CMake版本说明
cmake_minimum_required(VERSION 3.1.3)

#2.声明工程名称
project(user_server)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g -isystem /usr/include")

set(target "user_server")
set(test "user_client")

# 查找系统库
find_library(BRPC_LIB brpc PATHS /usr/lib/x86_64-linux-gnu REQUIRED)
find_library(PROTOBUF_LIB protobuf PATHS /usr/lib/x86_64-linux-gnu REQUIRED)
message(STATUS "找到brpc库: ${BRPC_LIB}")
message(STATUS "找到protobuf库: ${PROTOBUF_LIB}")

#3.检测并生成proto代码框架
set(proto_path ${CMAKE_CURRENT_SOURCE_DIR}/../proto)
set(proto_files base.proto user.proto file.proto)
set(proto_h  "")
set(proto_cc  "")
set(proto_srcs "")
foreach(proto_file ${proto_files})
    string(REPLACE  ".proto" ".pb.cc" proto_cc ${proto_file})
    string(REPLACE  ".proto" ".pb.h"  proto_h ${proto_file})
    if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${proto_cc})
        add_custom_command(
            PRE_BUILD 
            COMMAND protoc
            ARGS --experimental_allow_proto3_optional --cpp_out=${CMAKE_CURRENT_BINARY_DIR} -I ${proto_path} ${proto_path}/${proto_file}
            DEPENDS ${proto_path}/${proto_file}
            OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
            COMMENT "生成proto框架代码文件:" ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
        )
    endif()
    list(APPEND proto_srcs ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc})
endforeach()

#3.检测并生成odb代码框架
set(odb_path ${CMAKE_CURRENT_SOURCE_DIR}/../odb)
set(odb_files user.hxx)
set(odb_hxx  "")
set(odb_cxx  "")
set(odb_srcs "")
foreach(odb_file ${odb_files})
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
    list(APPEND odb_srcs ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx})
endforeach()

#4.获取源码目录下的所有源文件
set(src_files "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/source src_files)

#5.声明目标及依赖
add_executable(${target} ${src_files} ${proto_srcs} ${odb_srcs})

#6.设置头文件默认搜索路径
# 系统头文件优先
include_directories(BEFORE /usr/include)
include_directories(BEFORE /usr/include/x86_64-linux-gnu)
include_directories(${CMAKE_CURRENT_BINARY_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../odb)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../common)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../third)
include_directories(/usr/local/include)
include_directories(/usr/include/jsoncpp)

#7.设置需要链接的库
target_link_libraries(${target}
    hiredis
    redis++
    odb-mysql
    odb
    cpr
    elasticlient
    pthread
    gtest
    gflags
    spdlog
    fmt
    ${BRPC_LIB}        # 使用找到的brpc库
    ssl
    crypto
    ${PROTOBUF_LIB}    # 使用找到的protobuf库
    leveldb
    etcd-cpp-api
    cpprest
    /usr/local/lib/libjsoncpp.so.19
    /usr/local/lib/libcore.a
    curl
    ssl
    crypto
    jsoncpp
    uuid
)

# 检查brpc头文件是否存在
if(EXISTS "/usr/include/brpc")
    message(STATUS "找到brpc头文件: /usr/include/brpc")
    include_directories(/usr/include/brpc)
endif()

if(EXISTS "/usr/local/include/brpc")
    message(STATUS "找到brpc头文件: /usr/local/include/brpc")
    include_directories(/usr/local/include/brpc)
endif()

# 修改这里：使用 file(GLOB) 而不是 aux_source_directory，并排除 .pb.cc 文件
file(GLOB test_files "${CMAKE_CURRENT_SOURCE_DIR}/test/*.cc" "${CMAKE_CURRENT_SOURCE_DIR}/test/*.cpp")
# 过滤掉 .pb.cc 文件
list(FILTER test_files EXCLUDE REGEX ".*\\.pb\\.cc$")

add_executable(${test} ${test_files} ${proto_srcs})
target_link_libraries(${test}
    gtest
    fmt
    ${BRPC_LIB}        # 使用找到的brpc库
    gflags
    ssl
    crypto
    leveldb
    pthread
    ${PROTOBUF_LIB}    # 使用找到的protobuf库
    etcd-cpp-api
    cpprest
    curl
    ev
    amqpcpp
)

#8.设置安装路径
INSTALL(TARGETS ${target} ${test} RUNTIME DESTINATION bin)
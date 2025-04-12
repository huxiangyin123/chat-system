# 1、添加cmake版本说明
cmake_minimum_required(VERSION 3.1.3)
# 2、声明工程名称
project(transmite_server)

set(target "transmite_server")

set(CMAKE_CXX_STANDARD 17)  # Redis++需要C++17
#set(CMAKE_CXX_FLAGS ${CMAKE_CXX_FLAGS} -g)

# 3、 检测并生成odb框架代码
    #   1. 添加所需要的odb映射代码文件名称
set(proto_path ${CMAKE_CURRENT_SOURCE_DIR}/../proto)
set(proto_files user.proto transmite.proto base.proto)

#set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -g") #编译文件时加上-g 进行调试

#############################################################################################
    #   2. 检测框架代码文件是否已经生成
set(proto_hpp "")
set(proto_cc "")
set(proto_srcs "")
foreach(proto_file ${proto_files})
    #   3. 如果没有生成，则预定义生成指令 -- 用于在构建项目之前先生成框架代码
    string(REPLACE ".proto" ".pb.h" proto_hh ${proto_file})
    string(REPLACE ".proto" ".pb.cc" proto_cc ${proto_file})
    if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${proto_cc})
    add_custom_command(
        PRE_BUILD 
        COMMAND protoc
        ARGS  --cpp_out=${CMAKE_CURRENT_BINARY_DIR} -I ${proto_path} ${proto_path}/${proto_file}
        DEPENDS ${proto_path}/${proto_file}
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
        COMMENT "生成protobuf框架代码:" ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc}
       )
    endif()
    #   4. 将所有生成的框架源码文件名称保存起来
    list(APPEND proto_srcs ${CMAKE_CURRENT_BINARY_DIR}/${proto_cc})
endforeach()

#############################################################################################
#   1. 添加所需要的odb映射代码文件名称
set(odb_path ${CMAKE_CURRENT_SOURCE_DIR}/../odb)
set(odb_files chat_session_member.hxx)
    #   2. 检测框架代码文件是否已经生成
set(odb_hxx "")
set(odb_cxx "")
set(odb_srcs "")
foreach(odb_file ${odb_files})
    #   3. 如果没有生成，则预定义生成指令 -- 用于在构建项目之前先生成框架代码
    string(REPLACE ".hxx" "-odb.hxx" odb_hxx ${odb_file})
    string(REPLACE ".hxx" "-odb.cxx" odb_cxx ${odb_file})
    if(NOT EXISTS ${CMAKE_CURRENT_BINARY_DIR}${odb_cxx})
    add_custom_command(
        PRE_BUILD 
        COMMAND odb
        ARGS -d mysql --std c++11 --generate-query --generate-schema --profile boost/date-time ${odb_path}/${odb_file}
        DEPENDS ${odb_path}/${odb_file}
        OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
        COMMENT "生成odb框架代码:" ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx}
        )
    endif()
    #   4. 将所有生成的框架源码文件名称保存起来
    list(APPEND odb_srcs ${CMAKE_CURRENT_BINARY_DIR}/${odb_cxx})
endforeach()

#############################################################################################

# 4、获取源码目录下的所有源码文件
set(src_files "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/source src_files)
# 5、声明目标及依赖
add_executable(${target} ${src_files} ${proto_srcs} ${odb_srcs})

# 7、设置需要连接的库
target_link_libraries(${target} -lgflags 
                    -lspdlog -lbrpc -lssl -lcrypto 
                    -lprotobuf -lleveldb -letcd-cpp-api 
                    -lcpprest -lcurl -lodb-mysql -lodb -lodb-boost
                    -lpthread -ldl -lamqpcpp -lev)

#客户端代码编译
set(test_client "transmite_client")
set(test_files "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/test/transmite_test test_files)
add_executable(${test_client} ${test_files} ${proto_srcs})
target_link_libraries(${test_client} -pthread -lgtest -lgflags -lspdlog -lbrpc -lssl -lcrypto -lprotobuf -lleveldb -letcd-cpp-api -lcpprest -lcurl -ljsoncpp -ldl)


set(test_user_avatar_client "user_client_avatar")
set(test_user "")
aux_source_directory(${CMAKE_CURRENT_SOURCE_DIR}/test/user_test test_user)
add_executable(${test_user_avatar_client} ${test_user} ${proto_srcs})
target_link_libraries(${test_user_avatar_client} -pthread -lgtest -lgflags -lspdlog -lbrpc -lssl -lcrypto -lprotobuf -lleveldb -letcd-cpp-api -lcpprest -lcurl -ljsoncpp -ldl)

# 6、设置头文件默认搜索路径
include_directories(${CMAKE_CURRENT_BINARY_DIR})
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../common)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../odb)
include_directories(${CMAKE_CURRENT_SOURCE_DIR}/../third/include)

# 8、设置安装路径
INSTALL(TARGETS ${target} ${test_client} ${test_user_avatar_client} RUNTIME DESTINATION bin)
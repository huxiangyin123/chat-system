all:regist discover

regist:regist.cc
    g++ -std=c++17 $^ -o $@ -letcd-cpp-api -lcpprest -lspdlog -lpthread -lgflags
discover:discover.cc
    g++ -std=c++17 $^ -o $@ -letcd-cpp-api -lcpprest -lspdlog -lpthread -lgflags
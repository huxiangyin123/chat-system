all: regist discover
  
discover: discover.cc main.pb.cc
	g++ -std=c++17 -o $@ $^ -letcd-cpp-api -lcpprest \
                -lspdlog -lgflags -lbrpc -lleveldb -lssl \
                -lcrypto -lprotobuf -lpthread -ldl

regist: regist.cc main.pb.cc
	g++ -std=c++17 -o $@ $^ -letcd-cpp-api -lcpprest \
        -lspdlog -lgflags -lbrpc -lleveldb -lssl \
        -lcrypto -lprotobuf -lpthread -ldl

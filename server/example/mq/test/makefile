all: publish comsume

publish: publish.cc
	g++ -o $@ $^ -std=c++17 -lamqpcpp -lev -lpthread -ldl

comsume: comsume.cc
	g++ -o $@ $^ -std=c++17 -lamqpcpp -lev -lpthread -ldl
	
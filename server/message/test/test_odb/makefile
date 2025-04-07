CFLAGS = -I../../../odb/ -I./ -I../../../common/
main: main.cc message-odb.cxx
	g++ -o $@ $^ -std=c++17  $(CFLAGS) -lgflags -lodb-mysql -lodb -lodb-boost -lboost_date_time
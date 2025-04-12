CFLAGS = -I../../../odb/ -I./ -I../../../common/ -I./
main: main.cc chat_session-odb.cxx friend_apply-odb.cxx relation-odb.cxx chat_session_member-odb.cxx
	g++ -o $@ $^ -std=c++17  $(CFLAGS) -lgflags -lodb-mysql -lodb -lodb-boost -lboost_date_time
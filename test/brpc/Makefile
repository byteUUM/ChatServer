iall : server client
server : server.cc main.pb.cc
	g++ -std=c++17 $^ -o $@ -lbrpc /usr/local/lib/libprotobuf.so.31 -lgflags -lssl -lcrypto -lleveldb
client : client.cc main.pb.cc
	g++ -std=c++17 $^ -o $@ -lbrpc /usr/local/lib/libprotobuf.so.31 -lgflags -lssl -lcrypto -lleveldb



# all: server client

# server: server.cc main.pb.cc
# 	g++ -std=c++17 $^ -o $@ -lbrpc -lprotobuf -lgflags -lssl -lcrypto -lleveldb -pthread -lz

# client: client.cc main.pb.cc
# 	g++ -std=c++17 $^ -o $@ -lbrpc -lprotobuf -lgflags -lssl -lcrypto -lleveldb -pthread -lz

# clean:
# 	rm -f server client

# all: server client

# server: server.cc main.pb.cc
# 	g++ -std=c++17 $^ /usr/local/lib/libbrpc.a -lprotobuf -lgflags -lssl -lcrypto -lleveldb -pthread -lz -o $@

# client: client.cc main.pb.cc
# 	g++ -std=c++17 $^ /usr/local/lib/libbrpc.a -lprotobuf -lgflags -lssl -lcrypto -lleveldb -pthread -lz -o $@

# clean:
# 	rm -f server client
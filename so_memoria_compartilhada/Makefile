all: shm_chat

shm_chat: shm_chat.cpp
	g++ -std=c++17 -Wall -Wextra shm_chat.cpp -o shm_chat -pthread -lrt

clean:
	rm -f shm_chat

.PHONY: all clean

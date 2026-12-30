all: servidor cliente

servidor: servidor.cpp
	g++ -std=c++17 -Wall -Wextra servidor.cpp -o servidor

cliente: cliente.cpp
	g++ -std=c++17 -Wall -Wextra cliente.cpp -o cliente

clean:
	rm -f servidor cliente

.PHONY: all clean

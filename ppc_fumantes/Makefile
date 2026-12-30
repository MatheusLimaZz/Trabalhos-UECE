all: caso1_deadlock caso2_tres_fumantes caso3_doze_fumantes

caso1_deadlock: caso1_deadlock.c
	gcc -Wall -Wextra caso1_deadlock.c -o caso1_deadlock -pthread

caso2_tres_fumantes: caso2_tres_fumantes.c
	gcc -Wall -Wextra caso2_tres_fumantes.c -o caso2_tres_fumantes -pthread

caso3_doze_fumantes: caso3_doze_fumantes.cpp
	g++ -std=c++17 -Wall -Wextra caso3_doze_fumantes.cpp -o caso3_doze_fumantes -pthread

clean:
	rm -f caso1_deadlock caso2_tres_fumantes caso3_doze_fumantes

.PHONY: all clean

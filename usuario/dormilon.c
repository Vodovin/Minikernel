/*
 * usuario/dormilon.c
 *
 *  Minikernel. Versi�n 1.0
 *
 *  Fernando P�rez Costoya
 *
 */

/*
 * Programa de usuario que duerme dos veces.
 */

#include "servicios.h"

int main(){
	int id;

	id=obtener_id_pr();
	printf("dormilon (%d): comienza\n", id);

	/* primero duerme 1 segundo */
	printf("dormilon duerme %d segundo\n", (id+1));
	dormir((unsigned int)(id+1));


	printf("dormilon (%d): termina\n", id);
	return 0;
}

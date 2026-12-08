/*
 *  minikernel/include/kernel.h
 *
 *  Minikernel. Versi�n 1.0
 *
 *  Fernando P�rez Costoya
 *
 */

/*
 *
 * Fichero de cabecera que contiene definiciones usadas por kernel.c
 *
 *      SE DEBE MODIFICAR PARA INCLUIR NUEVA FUNCIONALIDAD
 *
 */

#ifndef _KERNEL_H
#define _KERNEL_H

#include "const.h"
#include "HAL.h"
#include "llamsis.h"

/*
 *
 * Definicion del tipo que corresponde con el BCP.
 * Se va a modificar al incluir la funcionalidad pedida.
 *
 */
typedef struct BCP_t *BCPptr;

typedef struct BCP_t {
		int id;				/* ident. del proceso */
        int estado;			/* TERMINADO|LISTO|EJECUCION|BLOQUEADO*/
        contexto_t contexto_regs;	/* copia de regs. de UCP */
        void * pila;			/* dir. inicial de la pila */
		BCPptr siguiente;		/* puntero a otro BCP */
		void *info_mem;			/* descriptor del mapa de memoria */

		// ----- DORMIR -----
		int tiempo_dormir; 		/*Almacena el tiempo que le queda al proceso para despertarse*/

		// ----- MUTEX -----
	 	int mutex_desc[NUM_MUT_PROC];

		// ----- ROUND ROBIN -----
	 	int ticks_rodaja;
} BCP;

/*
 *
 * Definicion del tipo que corresponde con la cabecera de una lista
 * de BCPs. Este tipo se puede usar para diversas listas (procesos listos,
 * procesos bloqueados en sem�foro, etc.).
 *
 */

typedef struct{
	BCP *primero;
	BCP *ultimo;
} lista_BCPs;

//Mutex
typedef struct{
	char nombre[MAX_NOM_MUT];
	//unsigned int mutexID;  //Esto esta implicito en el orden dentro del array
	int tipo;
	int bloqueado;
	int PID_bloqueo;
	lista_BCPs BCP_bloqueados;
	int num_procesos_abierto;
	

} mutex_t;

mutex_t mutexes[NUM_MUT]; 

#define RECURSIVO 1
#define NO_RECURSIVO 0
/*
 * Variable global que identifica el proceso actual
 */

BCP * p_proc_actual=NULL;

/*
 * Variable global que representa la tabla de procesos
 */

BCP tabla_procs[MAX_PROC];

/*
	----- DORMIR -----
	Variable global que tiene todos los procesos Dormidos
*/
lista_BCPs lista_dormidos={NULL,NULL};

///Mutex
lista_BCPs lista_quieren_crear_mutex= {NULL,NULL};

/*
 * Variable global que representa la cola de procesos listos
 */
lista_BCPs lista_listos= {NULL, NULL};

/*
 *
 * Definici�n del tipo que corresponde con una entrada en la tabla de
 * llamadas al sistema.
 *
 */
typedef struct{
	int (*fservicio)();
} servicio;


/*
 * Prototipos de las rutinas que realizan cada llamada al sistema
 */
int sis_crear_proceso();
int sis_terminar_proceso();
int sis_escribir();
int sis_dormir();
int sis_obtener_id();

int sis_crear_mutex();
int sis_abrir_mutex();
int sis_cerrar_mutex();
int sis_lock_mutex();
int sis_unlock_mutex();

/*
 * Variable global que contiene las rutinas que realizan cada llamada
 */
servicio tabla_servicios[NSERVICIOS]={	{sis_crear_proceso},
					{sis_terminar_proceso},
					{sis_escribir},
					{sis_dormir},
					{sis_obtener_id},
					{sis_crear_mutex},{sis_abrir_mutex},{sis_cerrar_mutex},{sis_lock_mutex},{sis_unlock_mutex}
					};


#endif /* _KERNEL_H */


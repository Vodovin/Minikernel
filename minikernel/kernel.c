/*
 *  kernel/kernel.c
 *
 *  Minikernel. Versi�n 1.0
 *
 *  Fernando P�rez Costoya
 *
 */

/*
 *
 * Fichero que contiene la funcionalidad del sistema operativo
 *
 */

#include "kernel.h" /* Contiene defs. usadas por este modulo */

/*
 *
 * Funciones relacionadas con la tabla de procesos:
 *	iniciar_tabla_proc buscar_BCP_libre
 *
 */
int cerrar_mutex(unsigned int mutexid); // Lo necesita alguna funcion
/*
 * Funci�n que inicia la tabla de procesos
 */
static void iniciar_tabla_proc()
{
	int i;

	for (i = 0; i < MAX_PROC; i++)
		tabla_procs[i].estado = NO_USADA;

	for (i = 0; i < NUM_MUT; i++)
	{
		// mutexes[i]=-1;
	}
}

/*
 * Funci�n que busca una entrada libre en la tabla de procesos
 */
static int buscar_BCP_libre()
{
	int i;

	for (i = 0; i < MAX_PROC; i++)
		if (tabla_procs[i].estado == NO_USADA)
			return i;
	return -1;
}

/*
 *
 * Funciones que facilitan el manejo de las listas de BCPs
 *	insertar_ultimo eliminar_primero eliminar_elem
 *
 * NOTA: PRIMERO SE DEBE LLAMAR A eliminar Y LUEGO A insertar
 */

/*
 * Inserta un BCP al final de la lista.
 */
static void insertar_ultimo(lista_BCPs *lista, BCP *proc)
{
	if (lista->primero == NULL)
		lista->primero = proc;
	else
		lista->ultimo->siguiente = proc;
	lista->ultimo = proc;
	proc->siguiente = NULL;
}

/*
 * Elimina el primer BCP de la lista.
 */
static void eliminar_primero(lista_BCPs *lista)
{

	if (lista->ultimo == lista->primero)
		lista->ultimo = NULL;
	lista->primero = lista->primero->siguiente;
}

/*
 * Elimina un determinado BCP de la lista.
 */
static void eliminar_elem(lista_BCPs *lista, BCP *proc)
{
	BCP *paux = lista->primero;

	if (paux == proc)
		eliminar_primero(lista);
	else
	{
		for (; ((paux) && (paux->siguiente != proc));
			 paux = paux->siguiente)
			;
		if (paux)
		{
			if (lista->ultimo == paux->siguiente)
				lista->ultimo = paux;
			paux->siguiente = paux->siguiente->siguiente;
		}
	}
}

/*
 *
 * Funciones relacionadas con la planificacion
 *	espera_int planificador
 */

/*
 * Espera a que se produzca una interrupcion
 */
static void espera_int()
{
	int nivel;

	// printk("-> NO HAY LISTOS. ESPERA INT\n");

	/* Baja al m�nimo el nivel de interrupci�n mientras espera */
	nivel = fijar_nivel_int(NIVEL_1);
	halt();
	fijar_nivel_int(nivel);
}

/*
 * Funci�n de planificacion que implementa un algoritmo FIFO.
 */
static BCP *planificador()
{
	while (lista_listos.primero == NULL)
		espera_int(); /* No hay nada que hacer */
	return lista_listos.primero;
}

/*
 *
 * Funcion auxiliar que termina proceso actual liberando sus recursos.
 * Usada por llamada terminar_proceso y por rutinas que tratan excepciones
 *
 */
static void liberar_proceso()
{
	BCP *p_proc_anterior;

	////MUTEX////
	for (int i = 0; i < NUM_MUT_PROC; i++)
	{
	//	printk("Se esta cerrando el proceso %d, va a intentar cerrar el mutex %d de su lista\n", p_proc_actual->id, i);
		if (p_proc_actual->mutex_desc[i] != -1)
		{
		//	printk("Se va a cerrar el mutex %d por parte del proceso %d por fin de proceso.\n",p_proc_actual->mutex_desc[i], p_proc_actual->id);
			cerrar_mutex(p_proc_actual->mutex_desc[i]);
		}
	}

	liberar_imagen(p_proc_actual->info_mem); /* liberar mapa */

	p_proc_actual->estado = TERMINADO;
	eliminar_primero(&lista_listos); /* proc. fuera de listos */

	/* Realizar cambio de contexto */
	p_proc_anterior = p_proc_actual;
	p_proc_actual = planificador();

	printk("-> C.CONTEXTO POR FIN: de %d a %d\n",
		   p_proc_anterior->id, p_proc_actual->id);

	liberar_pila(p_proc_anterior->pila);
	cambio_contexto(NULL, &(p_proc_actual->contexto_regs));
	return; /* no deber�a llegar aqui */
}

/*
 *
 * Funciones relacionadas con el tratamiento de interrupciones
 *	excepciones: exc_arit exc_mem
 *	interrupciones de reloj: int_reloj
 *	interrupciones del terminal: int_terminal
 *	llamadas al sistemas: llam_sis
 *	interrupciones SW: int_sw
 *
 */

/*
 * Tratamiento de excepciones aritmeticas
 */
static void exc_arit()
{

	if (!viene_de_modo_usuario())
		panico("excepcion aritmetica cuando estaba dentro del kernel");

	printk("-> EXCEPCION ARITMETICA EN PROC %d\n", p_proc_actual->id);
	liberar_proceso();

	return; /* no deber�a llegar aqui */
}

/*
 * Tratamiento de excepciones en el acceso a memoria
 */
static void exc_mem()
{

	if (!viene_de_modo_usuario())
		panico("excepcion de memoria cuando estaba dentro del kernel");

	printk("-> EXCEPCION DE MEMORIA EN PROC %d\n", p_proc_actual->id);
	liberar_proceso();

	return; /* no deber�a llegar aqui */
}

/*
 * Tratamiento de interrupciones de terminal
 */
static void int_terminal()
{
	char car;

	car = leer_puerto(DIR_TERMINAL);
	printk("-> TRATANDO INT. DE TERMINAL %c\n", car);

	return;
}

/*
 * Tratamiento de interrupciones de reloj
 */
static void int_reloj()
{

	// -----DORMIR-----

	// Fijar nivel de interrupcion
	int nivel_int = fijar_nivel_int(NIVEL_3);

	// Recudir tiempos processos
	BCP *procesoTemp = lista_dormidos.primero;

	while (procesoTemp != NULL)
	{
		procesoTemp->tiempo_dormir--;
		printk("Tiempo en dormir: %d \n", procesoTemp->tiempo_dormir);
		// Comprobar tiempo
		if (procesoTemp->tiempo_dormir <= 0)
		{
			// pasar a listo
	
			procesoTemp->estado = LISTO;
			// ROUND-ROBIN
			procesoTemp->ticks_rodaja = TICKS_POR_RODAJA;
			eliminar_elem(&lista_dormidos, procesoTemp);

			printk("--------Proceso %d despierto añadido a listos", procesoTemp->id);
			insertar_ultimo(&lista_listos, procesoTemp);
		}

		procesoTemp = procesoTemp->siguiente;
	}

	// ----- ROUND-ROBIN -----

	// Update ticks de rodaja
	if (p_proc_actual->estado == LISTO)
	{
		if (p_proc_actual->ticks_rodaja > 0)
		{
			p_proc_actual->ticks_rodaja--;
			printk("Proceso de id: %d\nTicks restantes: %d\n", p_proc_actual->id, p_proc_actual->ticks_rodaja);
		}
		if (p_proc_actual->ticks_rodaja <= 0)
		{
			printk("Proceso de id: %d\n Interrupcion SW\n", p_proc_actual->id);
			activar_int_SW();
		}
	}

	fijar_nivel_int(nivel_int);

	return;
}

/*
 * Tratamiento de llamadas al sistema
 */
static void tratar_llamsis()
{
	int nserv, res;

	nserv = leer_registro(0);
	if (nserv < NSERVICIOS)
		res = (tabla_servicios[nserv].fservicio)();
	else
		res = -1; /* servicio no existente */
	escribir_registro(0, res);
	return;
}

/*
 * Tratamiento de interrupciuones software
 */
static void int_sw()
{

	printk("-> TRATANDO INT. SW\n");
	// ROUND ROBIN
	if (lista_listos.primero == lista_listos.ultimo)
	{
		p_proc_actual->ticks_rodaja = TICKS_POR_RODAJA;
		printk("Proceso de id: %d\n Ticks reiniciados: %d", p_proc_actual->id, p_proc_actual->ticks_rodaja);
	}
	else
	{
		BCP *p_proc_ex = p_proc_actual;

		// Fijar un nivel de interrupcion
		int nivel_int = fijar_nivel_int(NIVEL_1);

		eliminar_elem(&lista_listos, p_proc_ex);
		insertar_ultimo(&lista_listos, p_proc_ex);

		// Desactivar el nivel de interrupcion
		fijar_nivel_int(nivel_int);

		// Cambio de contexto
		p_proc_actual = planificador();
		p_proc_actual->ticks_rodaja = TICKS_POR_RODAJA;

		printk("Cambio de contexto de %d a %d\n", p_proc_ex->id, p_proc_actual->id);
		cambio_contexto(&(p_proc_ex->contexto_regs), &(p_proc_actual->contexto_regs));
	}

	return;
}

/*
 *
 * Funcion auxiliar que crea un proceso reservando sus recursos.
 * Usada por llamada crear_proceso.
 *
 */
static int crear_tarea(char *prog)
{
	void *imagen, *pc_inicial;
	int error = 0;
	int proc;
	BCP *p_proc;

	proc = buscar_BCP_libre();
	if (proc == -1)
		return -1; /* no hay entrada libre */

	/* A rellenar el BCP ... */
	p_proc = &(tabla_procs[proc]);

	/* crea la imagen de memoria leyendo ejecutable */
	imagen = crear_imagen(prog, &pc_inicial);
	if (imagen)
	{
		p_proc->info_mem = imagen;
		p_proc->pila = crear_pila(TAM_PILA);
		fijar_contexto_ini(p_proc->info_mem, p_proc->pila, TAM_PILA,
						   pc_inicial,
						   &(p_proc->contexto_regs));
		p_proc->id = proc;
		p_proc->estado = LISTO;

		p_proc->tiempo_dormir = 0;

		// ----- ROUND-ROBIN -----
		p_proc->ticks_rodaja = TICKS_POR_RODAJA;

		/////MUTEX///
		for (int i = 0; i < NUM_MUT_PROC; i++)
		{
			p_proc->mutex_desc[i] = -1;
		}

		/////////////
		/* lo inserta al final de cola de listos */
		insertar_ultimo(&lista_listos, p_proc);
		error = 0;
	}
	else
		error = -1; /* fallo al crear imagen */

	return error;
}

/*
 *
 * Rutinas que llevan a cabo las llamadas al sistema
 *	sis_crear_proceso sis_escribir
 *
 */

/*
 * Tratamiento de llamada al sistema crear_proceso. Llama a la
 * funcion auxiliar crear_tarea sis_terminar_proceso
 */
int sis_crear_proceso()
{
	char *prog;
	int res;

	printk("-> PROC %d: CREAR PROCESO\n", p_proc_actual->id);
	prog = (char *)leer_registro(1);
	res = crear_tarea(prog);
	return res;
}

/*
 * Tratamiento de llamada al sistema escribir. Llama simplemente a la
 * funcion de apoyo escribir_ker
 */
int sis_escribir()
{
	char *texto;
	unsigned int longi;

	texto = (char *)leer_registro(1);
	longi = (unsigned int)leer_registro(2);

	escribir_ker(texto, longi);
	return 0;
}

/*
 * Tratamiento de llamada al sistema terminar_proceso. Llama a la
 * funcion auxiliar liberar_proceso
 */
int sis_terminar_proceso()
{

	printk("-> FIN PROCESO %d\n", p_proc_actual->id);

	liberar_proceso();

	return 0; /* no deber�a llegar aqui */
}
int bloquear_proceso(lista_BCPs *lista_destino)
{
	p_proc_actual->estado = BLOQUEADO;

	eliminar_primero(&lista_listos); // proc. fuera de listos
	insertar_ultimo(lista_destino, p_proc_actual);

	// Realizar cambio de contexto //

	BCP *p_temp = p_proc_actual;
	p_proc_actual = planificador();

	// Planificador Round Robin
	p_proc_actual->ticks_rodaja = TICKS_POR_RODAJA;

	

	cambio_contexto(&(p_temp->contexto_regs), &(p_proc_actual->contexto_regs));
	return 0;
}

/*
	----- DORMIR -----
	Tratamiento de llamada al sistema dormir. Llama a la funcion auxiliar
	dormir(unsigned int segundos)
 */
int dormir(unsigned int segundos)
{
	// Asignar el tiempo de Dormir ajustandolo a los TICK del programa
	p_proc_actual->tiempo_dormir = segundos * TICK;
	printk("-> Proceso dormido: %d\n", p_proc_actual->id);
	return bloquear_proceso(&lista_dormidos);
}
int sis_dormir()
{
	/* Guardar en una variable los segundos leeidos del registro ya que sino
	 no los asignas el sistema
	*/
	unsigned int segundos = (unsigned int)leer_registro(1);

	// Fijar un nivel de interrupcion
	int nivel_int = fijar_nivel_int(NIVEL_1);

	// Poner tiempo de dormir en el BCP
	//printk("Intento dormir %d segundos por el proceso: %d \n", segundos, p_proc_actual->id);

	// Comprobacion que recibe los segundos de leer_registro
	if (segundos == 0)
	{
		printk("Se ha dormido nada, es como un dormir(0).");
		return 0;
	}
	// Llamada a la funcion auxiliar de dormir, pasandole la variable segundos
	dormir(segundos);

	// Deshacer el nivel de interrupcion
	fijar_nivel_int(nivel_int);

	return 0;
}

// ROUND ROBIN
int tratar_int_sw()
{
	if (lista_listos.primero == lista_listos.ultimo)
	{
		p_proc_actual->ticks_rodaja = TICKS_POR_RODAJA;
		printk("Proceso de id: %d\n Ticks reiniciados: %d", p_proc_actual->id, p_proc_actual->ticks_rodaja);
	}
	else
	{
		BCP *p_proc_ex = p_proc_actual;

		int nivel_int = fijar_nivel_int(NIVEL_1);

		eliminar_elem(&lista_listos, p_proc_ex);
		insertar_ultimo(&lista_listos, p_proc_ex);

		fijar_nivel_int(nivel_int);

		p_proc_actual = planificador();
		p_proc_actual->ticks_rodaja = TICKS_POR_RODAJA;

		printk("Cambio de contexto de %d a %d\n", p_proc_ex->id, p_proc_actual->id);
		cambio_contexto(&(p_proc_ex->contexto_regs), &(p_proc_actual->contexto_regs));
	}
	return 0;
}

/*
 *
 *
 */
int sis_obtener_id()
{
	int id = p_proc_actual->id;
	printk("-> EL PROCESO %d OBTIENE SU ID", id);
	return id;
}
//////MUTEX/////
int string_iguales(char *A, char *B)
{
	int p = 0;

	while (1)
	{
		if (A[p] != B[p])
		{
			// printk("No eran iguales porque: %c y %c no son iguales.");
			return 0;
		}
		if (A[p] == '\0')
		{
			return 1;
		}
		p++;
	}

	return 0;
}
int mutex_abierto_proc(BCP *proc, unsigned int mutexid)
{
	for (int i = 0; i < NUM_MUT_PROC; i++)
	{
		if (proc->mutex_desc[i] == mutexid)
		{
			return 1;
		}
	}
	return 0;
}
int mutex_hueco_proc(BCP *proc)
{
	int hueco_libre_proc = -1;
	for (int i = 0; i < NUM_MUT_PROC; i++)
	{
		if (proc->mutex_desc[i] == -1)
		{ // En el array de los descriptores de mutex, si no hay un mutex ocupandolo, se pone -1
			hueco_libre_proc = i;
			break;
		}
	}
	return hueco_libre_proc;
}
int mutex_buscar_nombre(char *nombre)
{
	for (int i = 0; i < NUM_MUT; i++)
	{
		if (string_iguales(mutexes[i].nombre, nombre) == 1)
		{

			return i;
		}
	}
	return -1;
}

int crear_mutex(char *nombre, int tipo)
{
	int nivel_int = fijar_nivel_int(NIVEL_1);

	if (nombre == NULL || (tipo != RECURSIVO && tipo != NO_RECURSIVO))
	{
		printk("Los argumentos de esta llamada no son correctos\n");
		printk("argumentos: %s, %d\n", nombre, tipo);
		return -1;
	}
	// Crear el mutex
	// comprobar el tamaño de la cadena de caracters MAX_NOM_MUT. Si es mas, error.
	int tamano_nombre = 0;
	while (nombre[tamano_nombre] != NULL)
	{
		tamano_nombre++;
	}

	if (tamano_nombre > MAX_NOM_MUT)
	{
		printk("El tamaño del nombre del mutex (%d) es superior al permitido. \n", tamano_nombre);
		return -1;
	}
	if (tamano_nombre == 1)
	{
		printk("El mutex debe tener un nombre de al menos un caracter.\n");
		return -1;
	}

	// comprobar si el proceso puede tener mas mutex NUM_MUT_PROC. Si es mas, error
	int hueco_libre_proc = mutex_hueco_proc(p_proc_actual);
	if (hueco_libre_proc == -1)
	{
		printk("No hay hueco libre para un mutex adicional en este proceso");
		return -1;
	}
	//  comprobar si el mutex ya exisita, si ya exisitia error.
	if (mutex_buscar_nombre(nombre) != -1)
	{
		printk("Ya existe un mutex con el mismo nombre.\n");
		return -1;
	}
	//  comprobar numero maximo de mutex NUM_MUT. 
	//Si se ha llegado, bloquear el proceso hasta que se elimine algun mutex
	int hueco_libre_mut = -1;
	for (int i = 0; i < NUM_MUT; i++)
	{
		if (mutexes[i].nombre[0] == NULL)
		{
			hueco_libre_mut = i;
			break;
		}
	}

	if (hueco_libre_mut == -1)
	{
		printk("No hay hueco libre para un mutex adicional en el sistema.");

		bloquear_proceso(&lista_quieren_crear_mutex);
		// Hacer algo para que cuando continue cree el nuevo mutex
		return 0;
	}
	// Crear en si el mutex. tener en cuenta el tipo
	mutex_t *mutex = &mutexes[hueco_libre_mut];
	for (int i = 0; i <= tamano_nombre; i++)
	{ // copiar el nombre

		mutex->nombre[i] = nombre[i];
	}

	mutex->bloqueado = 0;
	mutex->PID_bloqueo = -1;
	mutex->tipo = tipo;
	mutex->num_procesos_abierto = 1; //Ya empieza con quien crea el mutex 
	p_proc_actual->mutex_desc[hueco_libre_proc] = hueco_libre_mut; // POner el descriptor del mutex

	fijar_nivel_int(nivel_int);
	// Todo correctp
	return hueco_libre_mut;
}
int abrir_mutex(char *nombre)
{
	// Mirar si existe el mutex, no? Si no error.
	int nivel_int = fijar_nivel_int(NIVEL_1);
	int mutex = mutex_buscar_nombre(nombre);
	if (mutex == -1)
	{
		printk("El mutex que se quiere abrir no existe.\n");
		return -1;
	}
	int hueco_libre_proc = mutex_hueco_proc(p_proc_actual);
	if (hueco_libre_proc == -1)
	{
		printk("No hay hueco libre para un mutex adicional en este proceso");
		return -1;
	}

	p_proc_actual->mutex_desc[hueco_libre_proc] = mutex; // POner el descriptor del mutex

	// Hacer algo en el propio mutex
	mutexes[mutex].num_procesos_abierto++;

	fijar_nivel_int(nivel_int);

	return mutex;
	// devolver el desacriptor del mutex (numero) al proceso
}
int lock(unsigned int mutexid)
{
	if (mutexid >= NUM_MUT)
	{
		printk("Este mutex no existe");
		return -1;
	}
	// MIrar si el proceso tiene abierto el mutex
	if (!mutex_abierto_proc(p_proc_actual, mutexid))
	{
		printk("El proceso no tiene el mutex abierto.\n");
		return -1;
	}
	// Mirar si el mutex esta bloqueado
	if (mutexes[mutexid].bloqueado)
	{
		
		if (mutexes[mutexid].PID_bloqueo == p_proc_actual->id)
		{
			if (mutexes[mutexid].tipo == RECURSIVO)
			{

				printk("El mutex era recursivo así que lo bloquea de nuevo");
				// Caso especial de volver a bloquear un mutex si es recursivo
				mutexes[mutexid].bloqueado++;
			}
			else
			{
				printk("Error: mutex '%s' no recursivo locck varias veces", mutexes[mutexid].nombre);
				return -1;
			}
		}
		else
		{
			printk("El proceso %d quiere mutex '%s' pero esta bloqueado", p_proc_actual->id, mutexes[mutexid].nombre);

			bloquear_proceso(&mutexes[mutexid].BCP_bloqueados);
			return 0;
			
		}
	}
	else
	{
		printk("El proceso %d quiere el mutex '%s' y lo coge", p_proc_actual->id, mutexes[mutexid].nombre);
		mutexes[mutexid].bloqueado++;
		mutexes[mutexid].PID_bloqueo = p_proc_actual->id;
	}
	return 0;
}
int unlock(unsigned int mutexid)
{
	if (mutexid >= NUM_MUT)
	{
		printk("Este mutex no existe");
		return -1;
	}
	// MIrar si el proceso tiene abierto el mutex
	if (!mutex_abierto_proc(p_proc_actual, mutexid))
	{
		printk("El proceso no tiene el mutex abierto.\n");
		return -1;
	}

	// Ver si el que intenta desbloquearlo es quien lo bloqueo
	if (mutexes[mutexid].PID_bloqueo != p_proc_actual->id)
	{
		printk("El proceso %d ha intentado desbloquear un mutex que no bloqueó previamente.");
		return -1;
	}
	// Revisar si esta bloqueado
	if (!mutexes[mutexid].bloqueado)
	{
		printk("El proceso %d ha intentado desbloquear un mutex que estaba liberado.");
		return -1;
	}
	// Desbloquear mutex una vez
	mutexes[mutexid].bloqueado--;
	if (mutexes[mutexid].bloqueado < 0)
		mutexes[mutexid].bloqueado = 0;
	if (!mutexes[mutexid].bloqueado)
	{
		//printk("\n\nSe ha liberado el mutex%s\n\n", mutexes[mutexid].nombre);
		// Reactivar algn proceso de la lista de bloqueados
		BCP *temp = mutexes[mutexid].BCP_bloqueados.primero;
		if (temp == NULL)
		{
			return 0;
		}
		temp->estado = LISTO;
		mutexes[mutexid].PID_bloqueo=temp->id;
		mutexes[mutexid].bloqueado++; // Hay que bloquearlo, porque no vuelve a hacer lock
		eliminar_primero(&mutexes[mutexid].BCP_bloqueados);
		insertar_ultimo(&lista_listos, temp);
	}
	return 0;
}
int cerrar_mutex(unsigned int mutexid)
{
	if (mutexid >= NUM_MUT)
	{
		printk("Este mutex no existe");
		return -1;
	}
	// MIrar si el proceso tiene abierto el mutex
	if (!mutex_abierto_proc(p_proc_actual, mutexid))
	{
		printk("El proceso no tiene el mutex abierto.\n");
		return -1;
	}
	// Si es está bloqueado por el propio proceso que lo cierra, desbloquearlo entero. *Independientmente del tipo
	//printk("\nSe esta cerrando el mutex %s que bloqueo por ultima vez el proceso %d. Yo soy el proc: %d\n", mutexes[mutexid].nombre, mutexes[mutexid].PID_bloqueo,p_proc_actual->id);
	if (mutexes[mutexid].PID_bloqueo == p_proc_actual->id )
	{
		if (mutexes[mutexid].bloqueado > 0)
		{

			mutexes[mutexid].bloqueado = 1;
			//printk("El proceso %d esta cerrando el mutex %s y lo tenia bloqueado.", p_proc_actual->id, mutexes[mutexid].nombre);
			unlock(mutexid);
		}
	}
	// Quitar el mutex del descriptor del proceso
	for (int i = 0; i < NUM_MUT_PROC; i++)
	{
		if (p_proc_actual->mutex_desc[i] == mutexid)
		{
			p_proc_actual->mutex_desc[i] = -1;
			break;
		}
	}


	mutexes[mutexid].num_procesos_abierto--;
	// Comprobar si quedan procesos con este mutex. Si no queda ninguno, se elimina. Y entonces se comprueba lo de si habia un proceso que queria crear un mutex
	//printk("\n\nEstamos cerranod un mutex, que, sin contar quien lo cierra, tiene %d procesos asociados.\n", mutexes[mutexid].num_procesos_abierto);
	if (mutexes[mutexid].num_procesos_abierto > 0)
	{
		// Si que hay procesos con esto abierto, no ocurre nada
		//printk("\n\nSe ha cerrado un mutex que otros (%d) procesos tienen abeirto\n\n", 	mutexes[mutexid].num_procesos_abierto);
		return 0;
	}
	else
	{

		// Borrar el mutex
				printk("Se ha borrado por completo el mutex %s", mutexes[mutexid].nombre);
		
		mutexes[mutexid].nombre[0] = '\0';

		mutexes[mutexid].bloqueado = 0;

		mutexes[mutexid].num_procesos_abierto = 0; // ya deberia serlo
		mutexes[mutexid].PID_bloqueo = -1;
		mutexes[mutexid].tipo = 0;

		BCP *p_creador = lista_quieren_crear_mutex.primero;
		if (p_creador != NULL)
		{

			p_creador->estado = LISTO;

			eliminar_primero(&lista_quieren_crear_mutex);
			insertar_ultimo(&lista_listos, p_creador);

			// tambien crearle el mutex, 
			BCP *p_temp = p_proc_actual;
			p_proc_actual = p_creador; // Va a hacer su funcion de crear de nuevo
			cambio_contexto(&p_temp->contexto_regs, &p_proc_actual->contexto_regs);
			sis_crear_mutex();
			cambio_contexto(&p_proc_actual->contexto_regs, &p_temp->contexto_regs);
			p_proc_actual = p_temp;
			//dejar que todo iga su curso como si nada
		}

	}

	return 0;
}
//////////MUTEX sis///////

int sis_crear_mutex()
{
	char *nombre = (char *)leer_registro(1);
	int tipo = (int)leer_registro(2);
	//printk("Llamado a crear mutex: %s, %d\n", nombre, tipo);
	return crear_mutex(nombre, tipo);
}
int sis_abrir_mutex()
{
	// printk("Se ha llamado a sis_abrir_umutex \n");
	char *nombre = (char *)leer_registro(1);
	return abrir_mutex(nombre);
}
int sis_cerrar_mutex()
{
	// printk("Se ha llamado a sis_cerra_mutex \n");
	unsigned int mutexid = (unsigned int)leer_registro(1);
	return cerrar_mutex(mutexid);
}
int sis_lock_mutex()
{
	// printk("Se ha llam ado a sis_lock_mutex \n");

	unsigned int mutexid = (unsigned int)leer_registro(1);
	return lock(mutexid);
}
int sis_unlock_mutex()
{
	// printk("Se ha llamdo a sis_unlock_mutex \n");

	unsigned int mutexid = (unsigned int)leer_registro(1);
	return unlock(mutexid);
}

/*
 *
 * Rutina de inicializaci�n invocada en arranque
 *
 */
int main()
{
	/* se llega con las interrupciones prohibidas */

	instal_man_int(EXC_ARITM, exc_arit);
	instal_man_int(EXC_MEM, exc_mem);
	instal_man_int(INT_RELOJ, int_reloj);
	instal_man_int(INT_TERMINAL, int_terminal);
	instal_man_int(LLAM_SIS, tratar_llamsis);
	instal_man_int(INT_SW, int_sw);

	iniciar_cont_int();		  /* inicia cont. interr. */
	iniciar_cont_reloj(TICK); /* fija frecuencia del reloj */
	iniciar_cont_teclado();	  /* inici cont. teclado */

	iniciar_tabla_proc(); /* inicia BCPs de tabla de procesos */

	/* crea proceso inicial */
	if (crear_tarea((void *)"init") < 0)
		panico("no encontrado el proceso inicial");

	/* activa proceso inicial */
	p_proc_actual = planificador();
	cambio_contexto(NULL, &(p_proc_actual->contexto_regs));
	panico("S.O. reactivado inesperadamente");
	return 0;
}

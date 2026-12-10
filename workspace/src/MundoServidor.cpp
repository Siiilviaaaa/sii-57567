// Mundo.cpp: implementation of the CMundo class.
//
//////////////////////////////////////////////////////////////////////
#include <fstream>
#include "MundoServidor.h"
#include "glut.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

//INCLUIR LIBRERIAS PARA LA FIFO
#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>

//LIBRERIAS MEMORIA COMPARTIDA
#include <sys/mman.h>
#include <sys/stat.h>
#include "DatosMemCompartida.h"

//LIBRERA THREAD
#include <pthread.h>
void* hilo_conexiones(void* d);

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CMundo::CMundo()
{
	Init();
}

CMundo::~CMundo()
{
    if (FIFO > 0) {
        close(FIFO);
    }

    for (int i = 0; i < conexiones.size(); i++)
    {
        conexiones[i].Close();
    }

    servidor.Close();
}

void CMundo::InitGL()
{
	//Habilitamos las luces, la renderizacion y el color de los materiales
	glEnable(GL_LIGHT0);
	glEnable(GL_LIGHTING);
	glEnable(GL_DEPTH_TEST);
	glEnable(GL_COLOR_MATERIAL);
	
	glMatrixMode(GL_PROJECTION);
	gluPerspective( 40.0, 800/600.0f, 0.1, 150);
}

void print(char *mensaje, int x, int y, float r, float g, float b)
{
	glDisable (GL_LIGHTING);

	glMatrixMode(GL_TEXTURE);
	glPushMatrix();
	glLoadIdentity();

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	gluOrtho2D(0, glutGet(GLUT_WINDOW_WIDTH), 0, glutGet(GLUT_WINDOW_HEIGHT) );

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glColor3f(r,g,b);
	glRasterPos3f(x, glutGet(GLUT_WINDOW_HEIGHT)-18-y, 0);
	int len = strlen (mensaje );
	for (int i = 0; i < len; i++) 
		glutBitmapCharacter (GLUT_BITMAP_HELVETICA_18, mensaje[i] );
		
	glMatrixMode(GL_TEXTURE);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glEnable( GL_DEPTH_TEST );
}
void CMundo::OnDraw()
{
	//Borrado de la pantalla	
   	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	//Para definir el punto de vista
	glMatrixMode(GL_MODELVIEW);	
	glLoadIdentity();
	
	gluLookAt(0.0, 0, 17,  // posicion del ojo
		0.0, 0.0, 0.0,      // hacia que punto mira  (0,0,0) 
		0.0, 1.0, 0.0);      // definimos hacia arriba (eje Y)    

	/////////////////
	///////////
	//		AQUI EMPIEZA MI DIBUJO
	char cad[100];
	sprintf(cad,"Jugador1: %d",puntos1);
	print(cad,10,0,1,1,1);
	sprintf(cad,"Jugador2: %d",puntos2);
	print(cad,650,0,1,1,1);
	int i;
	for(i=0;i<paredes.size();i++)
		paredes[i].Dibuja();

	fondo_izq.Dibuja();
	fondo_dcho.Dibuja();
	jugador1.Dibuja();
	jugador2.Dibuja();
	esfera.Dibuja();

	/////////////////
	///////////
	//		AQUI TERMINA MI DIBUJO
	////////////////////////////

	//Al final, cambiar el buffer
	glutSwapBuffers();
}

void CMundo::OnTimer(int value)
{	
	jugador1.Mueve(0.025f);
	jugador2.Mueve(0.025f);
	esfera.Mueve(0.025f);
	int i;
	for(i=0;i<paredes.size();i++)
	{
		paredes[i].Rebota(esfera);
		paredes[i].Rebota(jugador1);
		paredes[i].Rebota(jugador2);
	}

	jugador1.Rebota(esfera);
	jugador2.Rebota(esfera);
	if(fondo_izq.Rebota(esfera))
	{
		esfera.centro.x=0;
		esfera.centro.y=rand()/(float)RAND_MAX;
		esfera.velocidad.x=2+2*rand()/(float)RAND_MAX;
		esfera.velocidad.y=2+2*rand()/(float)RAND_MAX;
		puntos2++;
		
	//DATOS NUEVOS POR LA TUBERIA:
	char puntos_fifo[100];
	int n = sprintf(puntos_fifo, "Jugador 1: %d | Jugador 2: %d",puntos1,puntos2);
	write(FIFO,puntos_fifo,n);
	
	//COMPROBAR GANADOR (3 PUNTOS)
	if (puntos2>=3)
	{
		close(FIFO);
		exit(0);
	}
	}

	if(fondo_dcho.Rebota(esfera))
	{
		esfera.centro.x=0;
		esfera.centro.y=rand()/(float)RAND_MAX;
		esfera.velocidad.x=-2-2*rand()/(float)RAND_MAX;
		esfera.velocidad.y=-2-2*rand()/(float)RAND_MAX;
		puntos1++;
		
	//DATOS NUEVOS POR LA TUBERIA:
	char puntos_fifo[100];
	int n = sprintf(puntos_fifo, "Jugador 1: %d | Jugador 2: %d",puntos1,puntos2);
	write(FIFO,puntos_fifo,n);
	
	//COMPROBAR GANADOR (3 PUNTOS)
	if (puntos1>=3)
	{
		close(FIFO);
		exit(0);
	}

	}

//ENVIAR CORDENADAS A CLIENTE
char cad[200];

sprintf(cad, "%f %f %f %f %f %f %f %f %f %f %d %d",
        esfera.centro.x, esfera.centro.y,
        jugador1.x1, jugador1.y1, jugador1.x2, jugador1.y2,
        jugador2.x1, jugador2.y1, jugador2.x2, jugador2.y2,
        puntos1, puntos2);

for (int i = 0; i < conexiones.size(); i++)
{
    conexiones[i].Send(cad, strlen(cad) + 1);
}

}

void CMundo::OnKeyboardDown(unsigned char key, int x, int y)
{
	switch(key)
	{
//	case 'a':jugador1.velocidad.x=-1;break;
//	case 'd':jugador1.velocidad.x=1;break;
	case 's':jugador1.velocidad.y=-4;break;
	case 'w':jugador1.velocidad.y=4;break;
	case 'l':jugador2.velocidad.y=-4;break;
	case 'o':jugador2.velocidad.y=4;break;

	}
}

void CMundo::Init()
{
	Plano p;
//pared inferior
	p.x1=-7;p.y1=-5;
	p.x2=7;p.y2=-5;
	paredes.push_back(p);

//superior
	p.x1=-7;p.y1=5;
	p.x2=7;p.y2=5;
	paredes.push_back(p);

	fondo_izq.r=0;
	fondo_izq.x1=-7;fondo_izq.y1=-5;
	fondo_izq.x2=-7;fondo_izq.y2=5;

	fondo_dcho.r=0;
	fondo_dcho.x1=7;fondo_dcho.y1=-5;
	fondo_dcho.x2=7;fondo_dcho.y2=5;

	//a la izq
	jugador1.g=0;
	jugador1.x1=-6;jugador1.y1=-1;
	jugador1.x2=-6;jugador1.y2=1;

	//a la dcha
	jugador2.g=0;
	jugador2.x1=6;jugador2.y1=-1;
	jugador2.x2=6;jugador2.y2=1;
	
//AÑADIR LA FIFO
FIFO=open("fifo",O_WRONLY);

// Inicializar el socket del servidor
char ip[] = "127.0.0.1";
servidor.InitServer(ip, 6000);

// Crear el hilo que gestiona las conexiones
pthread_create(&thid1, NULL, hilo_conexiones, this);
}

void* hilo_conexiones(void* d)
{
    CMundo* p = (CMundo*) d;
    p->GestionaConexiones();
    return NULL;
}

struct DatosHilo {
    CMundo* mundo;
    int indice;
};

void* hilo_comandos(void* d)
{
    DatosHilo* datos = (DatosHilo*) d;

    CMundo* p = datos->mundo;
    int indice = datos->indice;

    delete datos;

    p->RecibeComandosJugador(indice);
    return NULL;
}

void CMundo::RecibeComandosJugador(int indice)
{
    while (1)
    {
        usleep(10);

        char cad[100];
        int n = conexiones[indice].Receive(cad, 1);

        if (n <= 0)
        {
            break;
        }

        unsigned char key = cad[0];

        if (indice == 0)
        {
            if (key == 's') jugador1.velocidad.y = -4;
            if (key == 'w') jugador1.velocidad.y = 4;
        }
        else if (indice == 1)
        {
            if (key == 'l') jugador2.velocidad.y = -4;
            if (key == 'o') jugador2.velocidad.y = 4;
        }
    }
}

void CMundo::GestionaConexiones()
{
    while (1)
    {
        Socket nueva = servidor.Accept();
        
        char nom[100];
        int n = nueva.Receive(nom, sizeof(nom) - 1);

        if (n <= 0) {
            nueva.Close();
            continue;
        }

        nom[n] = '\0';

        conexiones.push_back(nueva);
        nombres.push_back(nom);

        int indice = conexiones.size() - 1;

        printf("Cliente conectado: %s\n", nom);

        DatosHilo* datos = new DatosHilo;
        datos->mundo = this;
        datos->indice = indice;

        pthread_t hilo;
        pthread_create(&hilo, NULL, hilo_comandos, datos);
        pthread_detach(hilo);
    }
}

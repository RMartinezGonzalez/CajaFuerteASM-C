/* panel.c  -  Turbo C (C89 estricto)
    Compilar en Turbo C IDE: F9 o Ctrl+F9
    O desde DOSBox: tcc -ml panel.c

    PUENTE SERIAL DOSBOX:
    Como tu Arduino está en el COM4 de Windows, recuerda que en dosbox.conf usas:
    serial1=directserial realport:COM4
*/

#include <graphics.h>
#include <dos.h>
#include <bios.h>   /* Necesaria para bioscom() */
#include <conio.h>
#include <string.h>
#include <stdio.h>

/* =====================================================
    CONSTANTES
===================================================== */
#define MAX_PIN   7
#define BTN_W    60
#define BTN_H    55
#define BTN_GAP  10
#define PANEL_X  200
#define PANEL_Y   10
#define PANEL_W  270
#define PANEL_H  430

/* =====================================================
    COMUNICACION SERIAL CON ARDUINO
===================================================== */
#define COM_ARDUINO 0      /* 0 = COM1 dentro de Turbo C/DOSBox puenteado al COM4 real */
#define CMD_ABRIR   'A'
#define CMD_CERRAR  'C'

/* =====================================================
    NOTAS MUSICALES
===================================================== */
#define NOTA_RE   3214
#define NOTA_DO   4778
#define NOTA_SI   2415
#define NOTA_FA   3416
#define NOTA_SOL  3019
#define NOTA_MI   3619
#define NOTA_LA   2711

/* =====================================================
    DATOS GLOBALES
===================================================== */
char clave_correcta[MAX_PIN + 1] = "1234567";
char pin[MAX_PIN + 1];
int  pin_len;
int  caja_abierta; /* Controla si la caja está abierta o cerrada */

/* =====================================================
    ESTRUCTURA BOTON
===================================================== */
typedef struct {
    int  x, y, w, h;
    char label[4];
    int  valor;
} Boton;

Boton btns[12];

/* =====================================================
    RETARDOS - Ensamblador Inline con Labels
===================================================== */
void retardo()
{
    asm  push cx
    asm  push dx
    asm  mov  cx, 0008h
ret_l1:
    asm  mov  dx, 0FFFFh
ret_l2:
    asm  dec  dx
    asm  jnz  ret_l2
    asm  loop ret_l1
    asm  pop  dx
    asm  pop  cx
}

void retardo_largo()
{
    asm  push cx
    asm  push dx
    asm  mov  cx, 1500 
rl_l1:
    asm  mov  dx, 0FFFH
rl_l2:
    asm  dec  dx
    asm  jnz  rl_l2
    asm  loop rl_l1
    asm  pop  dx
    asm  pop  cx
}

/* =====================================================
    BOCINAS
===================================================== */
void tocar_nota(unsigned int bx_val)
{
    asm {
        mov  al, 0B6h
        out  43h, al
        mov  ax, bx_val
        out  42h, al
        mov  al, ah
        out  42h, al
        in   al, 61h
        or   al, 03h
        out  61h, al
    }
}

void apagar_bocina()
{
    asm {
        in   al, 61h
        and  al, 0FCh
        out  61h, al
    }
}

void nota(unsigned int divisor)
{
    tocar_nota(divisor);
    retardo();
    apagar_bocina();
}

void nota_larga(unsigned int divisor)
{
    tocar_nota(divisor);
    retardo_largo();
    apagar_bocina();
}

/* =====================================================
    MELODIAS
===================================================== */
void sonido_digito()
{
    tocar_nota(NOTA_RE);
    retardo();
    apagar_bocina();
}

void sonido_del()
{
    tocar_nota(NOTA_FA);
    retardo();
    apagar_bocina();
}

void melodia_correcta()
{
    nota_larga(NOTA_DO);   nota_larga(NOTA_DO);   nota_larga(NOTA_RE);
    nota_larga(NOTA_DO);   nota_larga(NOTA_FA);   nota_larga(NOTA_MI);
    nota_larga(NOTA_DO);   nota_larga(NOTA_DO);   nota_larga(NOTA_RE);
    nota_larga(NOTA_DO);   nota_larga(NOTA_SOL);  nota_larga(NOTA_FA);
    nota_larga(NOTA_DO);   nota_larga(NOTA_DO);   nota_larga(NOTA_DO);
    nota_larga(NOTA_LA);   nota_larga(NOTA_FA);   nota_larga(NOTA_MI);
    nota_larga(NOTA_RE);   nota_larga(NOTA_SI);   nota_larga(NOTA_SI);
    nota_larga(NOTA_LA);   nota_larga(NOTA_FA);   nota_larga(NOTA_SOL);
    nota_larga(NOTA_FA);
}

void melodia_incorrecta()
{
    int i;
    for(i = 0; i < 16; i++) {
        nota(NOTA_SI);
    }
}

void melodia_bienvenida()
{
    nota(NOTA_MI);   nota(NOTA_MI);   nota(NOTA_MI);
    nota(NOTA_DO);   nota(NOTA_MI);   nota_larga(NOTA_SOL);
    nota_larga(NOTA_DO);
}

/* =====================================================
    VALIDACION
===================================================== */
int validar_pin()
{
    int i;
    for (i = 0; i < MAX_PIN; i++) {
        if (pin[i] != clave_correcta[i])
            return 0;
    }
    return 1;
}

/* =====================================================
    SERIAL - EMISOR HACIA ARDUINO
===================================================== */
/* =====================================================
    SERIAL GENERAL - ENSAMBLADOR PURO A REGISTROS (COM1 = 0x3F8)
===================================================== */
void serial_init_arduino()
{
    /* 
       Configuramos el chip UART directo (8N1 a 9600 baudios):
       1. Habilitar DLAB (bit 7 de LCR) para meter los divisores de velocidad.
       2. Mandar divisor para 9600 baudios (0x000C).
       3. Desactivar DLAB y fijar 8 bits, sin paridad, 1 stop bit (0x03).
    */
    outportb(0x3F8 + 3, 0x80); /* Habilitar DLAB */
    outportb(0x3F8 + 0, 0x0C); /* Divisor bajo (DLL) */
    outportb(0x3F8 + 1, 0x00); /* Divisor alto (DLH) */
    outportb(0x3F8 + 3, 0x03); /* 8N1 y quitar DLAB */
    
    /* Activar RTS y DTR para despertar al Arduino (0x03) */
    outportb(0x3F8 + 4, 0x03);

    delay(2000); /* Esperamos los 2 segundos de rigor para el reset */
}

void serial_enviar(char comando)
{
    /* 
       Esperamos usando ensamble hasta que el registro LSR (0x3FD) 
       indique que el buffer de transmisión esté vacío (bit 5 libre).
    */
    while ((inportb(0x3F8 + 5) & 0x20) == 0);
    
    /* ¡BUM! Escupimos el carácter directo al registro de datos (0x3F8) */
    outportb(0x3F8, comando);
    delay(100);
}

/* =====================================================
    MOUSE - Interrupciones 33h
===================================================== */
int mouse_init()
{
    int ok;
    asm {
        mov ax, 0
        int 33h
        mov ok, ax
    }
    return ok != 0;
}

void mouse_mostrar()
{
    asm {
        mov ax, 1
        int 33h
    }
}

void mouse_ocultar()
{
    asm {
        mov ax, 2
        int 33h
    }
}

void mouse_estado(int *mx, int *my)
{
    int cx_val, dx_val;
    asm {
        mov ax, 3
        int 33h
        mov cx_val, cx
        mov dx_val, dx
    }
    *mx = cx_val;
    *my = dx_val;
}

int mouse_hubo_clic()
{
    int cnt;
    asm {
        mov ax, 5
        mov bx, 0
        int 33h
        mov cnt, bx
    }
    return cnt > 0;
}

/* =====================================================
    INICIALIZAR CONFIGURACION DE BOTONES
===================================================== */
void init_botones()
{
    int i, fila, col, x0, y0;
    int nums[10];

    x0 = PANEL_X + 15;
    y0 = PANEL_Y + 160;

    nums[0]=1; nums[1]=2; nums[2]=3;
    nums[3]=4; nums[4]=5; nums[5]=6;
    nums[6]=7; nums[7]=8; nums[8]=9;
    nums[9]=0;

    for (i = 0; i < 9; i++) {
        fila = i / 3;
        col  = i % 3;
        btns[i].x = x0 + col  * (BTN_W + BTN_GAP);
        btns[i].y = y0 + fila * (BTN_H + BTN_GAP);
        btns[i].w = BTN_W;
        btns[i].h = BTN_H;
        sprintf(btns[i].label, "%d", nums[i]);
        btns[i].valor = nums[i];
    }

    btns[9].x = x0 + BTN_W + BTN_GAP;
    btns[9].y = y0 + 3 * (BTN_H + BTN_GAP);
    btns[9].w = BTN_W;
    btns[9].h = BTN_H;
    strcpy(btns[9].label, "0");
    btns[9].valor = 0;

    btns[10].x = x0 + 2 * (BTN_W + BTN_GAP);
    btns[10].y = y0 + 3 * (BTN_H + BTN_GAP);
    btns[10].w = BTN_W;
    btns[10].h = BTN_H;
    strcpy(btns[10].label, "DEL");
    btns[10].valor = -1;

    btns[11].x = x0;
    btns[11].y = y0 + 4 * (BTN_H + BTN_GAP) + 6;
    btns[11].w = 3 * BTN_W + 2 * BTN_GAP;
    btns[11].h = 45;
    strcpy(btns[11].label, "OK");
    btns[11].valor = -2;
}

int en_boton(Boton *b, int mx, int my)
{
    return mx >= b->x && mx <= b->x + b->w &&
           my >= b->y && my <= b->y + b->h;
}

/* =====================================================
    DIBUJO DE BOTONES
===================================================== */
void dibujar_boton(int idx, int hover)
{
    int cx, cy;
    Boton *b;

    b  = &btns[idx];
    cx = b->x + b->w / 2;
    cy = b->y + b->h / 2;

    mouse_ocultar();

    if (b->valor == -2) {
        setfillstyle(SOLID_FILL, hover ? BLUE : DARKGRAY);
        setcolor(hover ? LIGHTCYAN : WHITE);
    } else {
        setfillstyle(SOLID_FILL, hover ? LIGHTBLUE : WHITE);
        setcolor(hover ? BLUE : DARKGRAY);
    }
    bar(b->x, b->y, b->x + b->w, b->y + b->h);
    rectangle(b->x, b->y, b->x + b->w, b->y + b->h);

    setcolor(DARKGRAY);
    line(b->x + 1, b->y + b->h, b->x + b->w, b->y + b->h);
    line(b->x + b->w, b->y + 1, b->x + b->w, b->y + b->h);

    setcolor(b->valor == -2 ? WHITE : DARKGRAY);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, 2);
    outtextxy(cx, cy, b->label);

    mouse_mostrar();
}

/* =====================================================
    DOTS - Indicadores del PIN
===================================================== */
void dibujar_dots(int estado)
{
    int i, r, sep, x0, y;

    r   = 9;
    sep = r * 2 + 8;
    x0  = PANEL_X + PANEL_W / 2 - (MAX_PIN * sep) / 2 + r;
    y   = PANEL_Y + 100;

    mouse_ocultar();
    for (i = 0; i < MAX_PIN; i++) {
        if (i < pin_len) {
            if      (estado == 1) setfillstyle(SOLID_FILL, GREEN);
            else if (estado == 2) setfillstyle(SOLID_FILL, RED);
            else                  setfillstyle(SOLID_FILL, BLUE);
        } else {
            setfillstyle(SOLID_FILL, WHITE);
        }
        setcolor(DARKGRAY);
        fillellipse(x0 + i * sep, y, r, r);
    }
    mouse_mostrar();
}

void limpiar_dots()
{
    mouse_ocultar();
    setfillstyle(SOLID_FILL, LIGHTGRAY);
    setcolor(LIGHTGRAY);
    bar(PANEL_X + 10, PANEL_Y + 80,
        PANEL_X + PANEL_W - 10, PANEL_Y + 120);
    mouse_mostrar();
    dibujar_dots(0);
}

void limpiar_pin()
{
    pin_len = 0;
    memset(pin, 0, sizeof(pin));
    limpiar_dots();
}

/* =====================================================
    MENSAJE DE ESTADO
===================================================== */
void mostrar_msg(char *msg, int color)
{
    mouse_ocultar();
    setfillstyle(SOLID_FILL, LIGHTGRAY);
    bar(PANEL_X + 10, PANEL_Y + 120,
        PANEL_X + PANEL_W - 10, PANEL_Y + 148);
    setcolor(color);
    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, 1);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    outtextxy(PANEL_X + PANEL_W / 2, PANEL_Y + 133, msg);
    mouse_mostrar();
}

/* =====================================================
    PANEL COMPLETO
===================================================== */
void dibujar_panel(int hover)
{
    int i, lx, ly;

    mouse_ocultar();

    setfillstyle(SOLID_FILL, LIGHTGRAY);
    setcolor(DARKGRAY);
    bar(PANEL_X, PANEL_Y, PANEL_X + PANEL_W, PANEL_Y + PANEL_H);
    rectangle(PANEL_X, PANEL_Y, PANEL_X + PANEL_W, PANEL_Y + PANEL_H);

    setcolor(WHITE);
    rectangle(PANEL_X + 3, PANEL_Y + 3,
              PANEL_X + PANEL_W - 3, PANEL_Y + PANEL_H - 3);

    setcolor(DARKGRAY);
    settextstyle(SANS_SERIF_FONT, HORIZ_DIR, 2);
    settextjustify(CENTER_TEXT, TOP_TEXT);
    outtextxy(PANEL_X + PANEL_W / 2, PANEL_Y + 14, "INGRESA TU PIN");

    line(PANEL_X + 10, PANEL_Y + 48,
         PANEL_X + PANEL_W - 10, PANEL_Y + 48);

    lx = PANEL_X + PANEL_W / 2;
    ly = PANEL_Y + 68;
    setcolor(DARKGRAY);
    setfillstyle(SOLID_FILL, DARKGRAY);
    bar(lx - 10, ly, lx + 10, ly + 12);
    setfillstyle(SOLID_FILL, LIGHTGRAY);
    bar(lx - 4, ly + 3, lx + 4, ly + 10);
    setcolor(DARKGRAY);
    arc(lx, ly, 0, 180, 10);

    mouse_mostrar();

    dibujar_dots(0);
    mostrar_msg("Haz clic en los numeros", DARKGRAY);
    for (i = 0; i < 12; i++)
        dibujar_boton(i, hover == i);
}

/* =====================================================
    LOGICA OK
===================================================== */
void procesar_ok()
{
    if (pin_len < MAX_PIN) {
        mostrar_msg("Ingresa 7 digitos", RED);
        return;
    }

    if (validar_pin()) {
        dibujar_dots(1);
        mostrar_msg("*** Clave Correcta ***", GREEN);
        
        /* Envía 'A' para ejecutar abrirCaja() en Arduino */
        serial_enviar(CMD_ABRIR);
        caja_abierta = 1;
        
        melodia_correcta();
        
        limpiar_pin();
        mostrar_msg("Caja abierta. Presiona C", GREEN);
    } else {
        dibujar_dots(2);
        mostrar_msg("Clave Incorrecta", RED);
        melodia_incorrecta();
        
        limpiar_pin();
        mostrar_msg("Haz clic en los numeros", DARKGRAY);
    }
}

/* =====================================================
    MAIN
===================================================== */
int main()
{
    int gdriver, gmode;
    int hover_prev, hover_cur;
    int corriendo;
    int mx, my, i, v;
    char k;

    gdriver    = DETECT;
    gmode      = 0;
    hover_prev = -1;
    hover_cur  = -1;
    corriendo  = 1;
    mx = 0;
    my = 0;

    memset(pin, 0, sizeof(pin));
    pin_len = 0;
    caja_abierta = 0;

    initgraph(&gdriver, &gmode, "C:\\TURBOC3\\BGI");
    if (graphresult() != grOk) {
        printf("Error BGI. Ajusta la ruta en initgraph()\n");
        return 1;
    }

    if (!mouse_init()) {
        closegraph();
        printf("Mouse no detectado.\n");
        return 1;
    }

    /* Inicializa comunicación con el COM4 físico puenteado */
    serial_init_arduino();

    init_botones();
    mouse_mostrar();
    dibujar_panel(-1);
    melodia_bienvenida();

    while (corriendo) {

        /* Hover */
        mouse_estado(&mx, &my);
        hover_cur = -1;
        for (i = 0; i < 12; i++) {
            if (en_boton(&btns[i], mx, my)) {
                hover_cur = i;
                break;
            }
        }

        if (hover_cur != hover_prev) {
            if (hover_prev >= 0) dibujar_boton(hover_prev, 0);
            if (hover_cur  >= 0) dibujar_boton(hover_cur,  1);
            hover_prev = hover_cur;
        }

        /* Clic mouse */
        if (mouse_hubo_clic() && hover_cur >= 0) {
            v = btns[hover_cur].valor;

            if (caja_abierta) {
                mostrar_msg("Caja abierta. Presiona C", GREEN);
            } else {
                if (v >= 0 && pin_len < MAX_PIN) {
                    sonido_digito();
                    pin[pin_len++] = '0' + v;
                    pin[pin_len]   = '\0';
                    dibujar_dots(0);
                    mostrar_msg("", DARKGRAY);

                } else if (v == -1 && pin_len > 0) {
                    sonido_del();
                    pin[--pin_len] = '\0';
                    limpiar_dots();
                    mostrar_msg("", DARKGRAY);

                } else if (v == -2) {
                    procesar_ok();
                }
            }
            retardo();   /* Antirrebote usando tu función de ensamble */
        }

        /* Teclado */
        if (kbhit()) {
            k = getch();
            
            /* Si la caja está abierta, presionar C ejecuta cerrarCaja() en Arduino */
            if (caja_abierta && (k == 'c' || k == 'C')) {
                serial_enviar(CMD_CERRAR);
                caja_abierta = 0;
                
                mostrar_msg("Caja cerrada", DARKGRAY);
                delay(800);
                
                limpiar_pin();
                mostrar_msg("Haz clic en los numeros", DARKGRAY);
                continue;
            }

            /* Entrada normal del PIN si está cerrada */
            if (!caja_abierta && k >= '0' && k <= '9' && pin_len < MAX_PIN) {
                sonido_digito();
                pin[pin_len++] = k;
                pin[pin_len]   = '\0';
                dibujar_dots(0);
                mostrar_msg("", DARKGRAY);

            } else if (!caja_abierta && k == 8 && pin_len > 0) {
                sonido_del();
                pin[--pin_len] = '\0';
                limpiar_dots();

            } else if (!caja_abierta && k == 13) {
                procesar_ok();

            } else if (k == 27) {
                corriendo = 0;
            }
        }
    }

    mouse_ocultar();
    closegraph();
    return 0;
}
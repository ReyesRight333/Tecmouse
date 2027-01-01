// TecMouse 1.0: teclado y mouse USB como GamePad, con teclas por juego en la SD
#include <wups.h>
#include <vpad/input.h>
#include <nsyshid/hid.h>
#include <coreinit/title.h>
#include <atomic>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

WUPS_PLUGIN_NAME("TecMouse");
WUPS_PLUGIN_DESCRIPTION("Teclado y mouse como GamePad");
WUPS_PLUGIN_VERSION("1.0");
WUPS_PLUGIN_AUTHOR("usuario");
WUPS_PLUGIN_LICENSE("GPL");
WUPS_USE_WUT_DEVOPTAB();

#define CARPETA "fs:/vol/external01/wiiu/tecmouse"

/* ---------- Teclado y mouse ---------- */
struct Aparato {
    uint32_t handle, tam;
    uint8_t tipo;                 // 0 libre, 1 teclado, 2 mouse
    alignas(64) uint8_t buf[64];
};
static Aparato aparatos[4];
static HIDClient cliente;
static std::atomic<bool> teclas[256];
static std::atomic<uint8_t> modif, clics;
static std::atomic<int> movX, movY, rueda;

static void limpiar() {
    for (auto &t : teclas) t = false;
    modif = 0; clics = 0; movX = 0; movY = 0; rueda = 0;
}

static void leido(uint32_t h, int32_t err, uint8_t *b, uint32_t n, void *ctx) {
    Aparato *a = (Aparato *) ctx;
    if (err < 0 || !a->tipo) return;
    if (a->tipo == 1 && n >= 8) {
        modif = b[0];
        bool nuevas[256] = {};
        for (int i = 2; i < 8; i++) nuevas[b[i]] = true;
        for (int i = 4; i < 0xE0; i++) teclas[i] = nuevas[i];
    } else if (a->tipo == 2 && n >= 3) {
        clics = b[0];
        movX += (int8_t) b[1];
        movY += (int8_t) b[2];
        if (n >= 4 && b[3]) rueda = (int8_t) b[3] > 0 ? 1 : -1;
    }
    HIDRead(h, a->buf, a->tam, leido, a);
}

static void listo(uint32_t h, int32_t err, uint8_t *, uint32_t, void *ctx) {
    Aparato *a = (Aparato *) ctx;
    if (err >= 0) HIDRead(h, a->buf, a->tam, leido, a);
}

static int32_t conectado(HIDClient *, HIDDevice *d, HIDAttachEvent ev) {
    if (ev == HID_DEVICE_DETACH) {
        for (auto &a : aparatos)
            if (a.tipo && a.handle == d->handle) a.tipo = 0;
        limpiar();
        return 0;
    }
    if (d->subClass != 1 || (d->protocol != 1 && d->protocol != 2)) return 0;
    for (auto &a : aparatos) {
        if (a.tipo) continue;
        a.handle = d->handle;
        a.tipo = d->protocol;
        a.tam = d->maxPacketSizeRx < sizeof(a.buf) ? d->maxPacketSizeRx : sizeof(a.buf);
        HIDSetProtocol(d->handle, d->interfaceIndex, 0, listo, &a);
        return 1;
    }
    return 0;
}

/* ---------- Nombres de teclas y acciones ---------- */
struct Nombre { const char *texto; uint32_t valor; };

static const Nombre TECLAS[] = {
    {"ESPACIO", 0x2C}, {"ENTER", 0x28}, {"ESC", 0x29}, {"BORRAR", 0x2A}, {"TAB", 0x2B},
    {"DERECHA", 0x4F}, {"IZQUIERDA", 0x50}, {"ABAJO", 0x51}, {"ARRIBA", 0x52},
    {"CTRL", 0xE0}, {"SHIFT", 0xE1}, {"ALT", 0xE2},
    {"CLIC_IZQ", 0xF0}, {"CLIC_DER", 0xF1}, {"CLIC_MEDIO", 0xF2},
    {"RUEDA_ARRIBA", 0xF3}, {"RUEDA_ABAJO", 0xF4}};

enum { LS_ARRIBA = 1, LS_ABAJO, LS_IZQ, LS_DER, AGACHAR, CORRER };

// Los valores menores que 16 con ESPECIAL son acciones de palanca
#define ESPECIAL 0x80000000u
static const Nombre ACCIONES[] = {
    {"A", VPAD_BUTTON_A}, {"B", VPAD_BUTTON_B}, {"X", VPAD_BUTTON_X}, {"Y", VPAD_BUTTON_Y},
    {"L", VPAD_BUTTON_L}, {"R", VPAD_BUTTON_R}, {"ZL", VPAD_BUTTON_ZL}, {"ZR", VPAD_BUTTON_ZR},
    {"MAS", VPAD_BUTTON_PLUS}, {"MENOS", VPAD_BUTTON_MINUS},
    {"ARRIBA", VPAD_BUTTON_UP}, {"ABAJO", VPAD_BUTTON_DOWN},
    {"IZQUIERDA", VPAD_BUTTON_LEFT}, {"DERECHA", VPAD_BUTTON_RIGHT},
    {"L3", VPAD_BUTTON_STICK_L}, {"R3", VPAD_BUTTON_STICK_R},
    {"LS_ARRIBA", ESPECIAL | LS_ARRIBA}, {"LS_ABAJO", ESPECIAL | LS_ABAJO},
    {"LS_IZQ", ESPECIAL | LS_IZQ}, {"LS_DER", ESPECIAL | LS_DER},
    {"AGACHAR", ESPECIAL | AGACHAR}, {"CORRER", ESPECIAL | CORRER}};

static const char *BASE =
    "# TECLA=ACCION\nMOUSE=CAMARA\nSENSIBILIDAD=6\n"
    "W=LS_ARRIBA\nS=LS_ABAJO\nA=LS_IZQ\nD=LS_DER\n"
    "ESPACIO=A\nQ=B\nE=Y\nC=X\nSHIFT=AGACHAR\nCTRL=CORRER\nF5=L3\n"
    "CLIC_IZQ=ZR\nCLIC_DER=ZL\nRUEDA_ARRIBA=L\nRUEDA_ABAJO=R\n"
    "ESC=MAS\nTAB=MENOS\nBORRAR=B\n"
    "ARRIBA=ARRIBA\nABAJO=ABAJO\nIZQUIERDA=IZQUIERDA\nDERECHA=DERECHA\n";

static const char *KART =
    "# TECLA=ACCION\nMOUSE=NADA\n"
    "W=A\nS=B\nA=LS_IZQ\nD=LS_DER\nESPACIO=R\nCLIC_DER=R\nCLIC_IZQ=ZL\nSHIFT=ZL\n"
    "E=X\nENTER=A\nBORRAR=B\nESC=MAS\nTAB=MENOS\n"
    "ARRIBA=ARRIBA\nABAJO=ABAJO\nIZQUIERDA=IZQUIERDA\nDERECHA=DERECHA\n";

/* ---------- Configuracion ---------- */
static uint32_t mapa[256];
static bool camara = true;
static float sens = 0.06f;

static int codigo(const char *s) {
    if (strlen(s) == 1) {
        if (s[0] >= 'A' && s[0] <= 'Z') return 0x04 + s[0] - 'A';
        if (s[0] >= '1' && s[0] <= '9') return 0x1E + s[0] - '1';
        if (s[0] == '0') return 0x27;
    }
    if (s[0] == 'F' && isdigit((unsigned char) s[1])) {
        int n = atoi(s + 1);
        if (n >= 1 && n <= 12) return 0x39 + n;
    }
    for (auto &t : TECLAS)
        if (!strcmp(s, t.texto)) return t.valor;
    return -1;
}

static void linea(char *s) {
    char limpio[64];
    int n = 0;
    for (; *s && *s != '#' && n < 63; s++)
        if (!isspace((unsigned char) *s)) limpio[n++] = toupper((unsigned char) *s);
    limpio[n] = 0;
    char *valor = strchr(limpio, '=');
    if (!valor) return;
    *valor++ = 0;
    if (!strcmp(limpio, "MOUSE")) camara = !strcmp(valor, "CAMARA");
    else if (!strcmp(limpio, "SENSIBILIDAD")) sens = atoi(valor) * 0.01f;
    else {
        int k = codigo(limpio);
        if (k < 0) return;
        for (auto &a : ACCIONES)
            if (!strcmp(valor, a.texto)) mapa[k] = a.valor;
    }
}

static void crear(const char *ruta, const char *texto) {
    FILE *f = fopen(ruta, "r");
    if (!f) {
        f = fopen(ruta, "w");
        if (f) fputs(texto, f);
    }
    if (f) fclose(f);
}

static void cargar() {
    unsigned long long id = OSGetTitleID();
    char ruta[128], s[128];
    mkdir(CARPETA, 0777);
    crear(CARPETA "/general.txt", BASE);
    const char *regiones[] = {"EB", "EC", "ED"};   // Mario Kart 8
    for (auto r : regiones) {
        snprintf(ruta, sizeof(ruta), CARPETA "/000500001010%s00.txt", r);
        if (id == strtoull(ruta + strlen(CARPETA) + 1, NULL, 16)) crear(ruta, KART);
    }
    // ultimo.txt dice el nombre que debe tener el archivo del juego abierto
    FILE *f = fopen(CARPETA "/ultimo.txt", "w");
    if (f) { fprintf(f, "%016llX.txt\n", id); fclose(f); }

    memset(mapa, 0, sizeof(mapa));
    camara = true;
    sens = 0.06f;
    snprintf(ruta, sizeof(ruta), CARPETA "/%016llX.txt", id);
    f = fopen(ruta, "r");
    if (!f) f = fopen(CARPETA "/general.txt", "r");
    if (!f) {                       // sin SD: usar los valores base
        char copia[1024];
        snprintf(copia, sizeof(copia), "%s", BASE);
        for (char *p = strtok(copia, "\n"); p; p = strtok(NULL, "\n")) linea(p);
        return;
    }
    while (fgets(s, sizeof(s), f)) linea(s);
    fclose(f);
}

/* ---------- GamePad ---------- */
DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buf, uint32_t count, VPADReadError *error) {
    int32_t r = real_VPADRead(chan, buf, count, error);
    if (chan != VPAD_CHAN_0 || r <= 0 || !buf) return r;

    bool on[256];
    for (int i = 0; i < 256; i++) on[i] = teclas[i];
    uint8_t md = modif, cl = clics;
    on[0xE0] = md & 0x11; on[0xE1] = md & 0x22; on[0xE2] = md & 0x44;
    on[0xF0] = cl & 1; on[0xF1] = cl & 2; on[0xF2] = cl & 4;
    static int pulso = 0, dir = 0;
    int w = rueda.exchange(0);
    if (w) { dir = w; pulso = 4; }
    if (pulso > 0) { pulso--; on[dir > 0 ? 0xF3 : 0xF4] = true; }

    uint32_t m = 0;
    bool palanca[8] = {};
    for (int i = 0; i < 256; i++) {
        if (!on[i] || !mapa[i]) continue;
        if (mapa[i] & ESPECIAL) palanca[mapa[i] & 7] = true;
        else m |= mapa[i];
    }

    // Agacharse mantenido: un toque de R3 al pulsar y otro al soltar
    static bool agachado = false;
    static int toque = 0;
    if (toque > 0) { if (toque > 3) m |= VPAD_BUTTON_STICK_R; toque--; }
    else if (palanca[AGACHAR] != agachado) { agachado = palanca[AGACHAR]; toque = 6; }

    static uint32_t antes = 0;
    buf[0].hold |= m;
    buf[0].trigger |= m & ~antes;
    buf[0].release |= antes & ~m;
    antes = m;

    if (palanca[LS_ARRIBA]) buf[0].leftStick.y = 1.0f;
    if (palanca[LS_ABAJO]) buf[0].leftStick.y = -1.0f;
    if (palanca[LS_IZQ]) buf[0].leftStick.x = -1.0f;
    if (palanca[LS_DER]) buf[0].leftStick.x = 1.0f;

    // Correr: imita el doble toque hacia adelante
    static int carrera = 0;
    static bool correrAntes = false;
    if (palanca[CORRER] && !correrAntes && palanca[LS_ARRIBA]) carrera = 12;
    correrAntes = palanca[CORRER];
    if (carrera > 0) {
        buf[0].leftStick.y = (carrera > 8 || carrera <= 4) ? 0.0f : 1.0f;
        carrera--;
    }

    float x = movX.exchange(0) * sens, y = -movY.exchange(0) * sens;
    if (camara) {
        if (x != 0) buf[0].rightStick.x = x > 1 ? 1 : x < -1 ? -1 : x;
        if (y != 0) buf[0].rightStick.y = y > 1 ? 1 : y < -1 ? -1 : y;
    }
    return r;
}
WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);

ON_APPLICATION_START() {
    for (auto &a : aparatos) a.tipo = 0;
    limpiar();
    cargar();
    HIDSetup();
    HIDAddClient(&cliente, conectado);
}

ON_APPLICATION_REQUESTS_EXIT() {
    HIDDelClient(&cliente);
    HIDTeardown();
}

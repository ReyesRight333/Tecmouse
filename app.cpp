// TecMouse Editor: cambia las teclas de cada juego (archivos que lee el plugin)
#include <coreinit/cache.h>
#include <coreinit/screen.h>
#include <vpad/input.h>
#include <whb/proc.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <map>
#include <string>

#define DIR_SD "fs:/vol/external01/wiiu/tecmouse"

static const char *ACC[] = {"A","B","X","Y","L","R","ZL","ZR","MAS","MENOS","L3","R3",
    "ARRIBA","ABAJO","IZQUIERDA","DERECHA","LS_ARRIBA","LS_ABAJO","LS_IZQ","LS_DER","AGACHAR","CORRER"};
static const int NACC = 22, FILAS = NACC + 2;   // + MOUSE y SENSIBILIDAD

static const char *TEC[] = {"-","A","B","C","D","E","F","G","H","I","J","K","L","M","N","O","P","Q","R",
    "S","T","U","V","W","X","Y","Z","0","1","2","3","4","5","6","7","8","9","ESPACIO","ENTER","ESC",
    "TAB","BORRAR","SHIFT","CTRL","ALT","ARRIBA","ABAJO","IZQUIERDA","DERECHA","CLIC_IZQ","CLIC_DER",
    "CLIC_MEDIO","RUEDA_ARRIBA","RUEDA_ABAJO","F1","F2","F3","F4","F5","F6"};
static const int NTEC = sizeof(TEC) / sizeof(TEC[0]);

struct Perfil { const char *nombre; const char *archivos[3]; };
static const Perfil PERFILES[] = {
    {"General", {"general", 0, 0}},
    {"Minecraft", {"00050000101D9D00", "00050000101D7500", "00050000101DBE00"}},
    {"Mario Kart 8", {"000500001010EC00", "000500001010ED00", "000500001010EB00"}}};

static std::map<std::string, std::string> teclas;   // tecla -> accion
static int perfil = 0, fila = 0, ranura = 0, sens = 6;
static bool camara = true;
static const char *aviso = "";

static void porDefecto() {
    teclas = {{"W","LS_ARRIBA"},{"S","LS_ABAJO"},{"A","LS_IZQ"},{"D","LS_DER"},{"ESC","MAS"},
        {"TAB","MENOS"},{"BORRAR","B"},{"ARRIBA","ARRIBA"},{"ABAJO","ABAJO"},
        {"IZQUIERDA","IZQUIERDA"},{"DERECHA","DERECHA"}};
    camara = perfil != 2;
    sens = 6;
    const char *base[][2] = {{"ESPACIO","A"},{"Q","B"},{"E","Y"},{"C","X"},{"SHIFT","AGACHAR"},
        {"CTRL","CORRER"},{"F5","L3"},{"CLIC_IZQ","ZR"},{"CLIC_DER","ZL"},{"RUEDA_ARRIBA","L"},{"RUEDA_ABAJO","R"}};
    const char *kart[][2] = {{"W","A"},{"S","B"},{"ESPACIO","R"},{"CLIC_DER","R"},{"CLIC_IZQ","ZL"},
        {"SHIFT","ZL"},{"E","X"},{"ENTER","A"}};
    if (perfil == 2) for (auto &k : kart) teclas[k[0]] = k[1];
    else for (auto &k : base) teclas[k[0]] = k[1];
}

static std::string ruta(const char *n) { return std::string(DIR_SD "/") + n + ".txt"; }

static void cargar() {
    porDefecto();
    FILE *f = NULL;
    for (auto n : PERFILES[perfil].archivos)
        if (n && !f) f = fopen(ruta(n).c_str(), "r");
    if (!f) return;
    teclas.clear();
    char s[128], k[32], v[32];
    while (fgets(s, sizeof(s), f)) {
        if (s[0] == '#' || sscanf(s, " %31[^= ] = %31s", k, v) != 2) continue;
        if (!strcmp(k, "MOUSE")) camara = !strcmp(v, "CAMARA");
        else if (!strcmp(k, "SENSIBILIDAD")) sscanf(v, "%d", &sens);
        else teclas[k] = v;
    }
    fclose(f);
}

static void guardar() {
    mkdir(DIR_SD, 0777);
    bool ok = true;
    for (auto n : PERFILES[perfil].archivos) {
        if (!n) continue;
        FILE *f = fopen(ruta(n).c_str(), "w");
        if (!f) { ok = false; continue; }
        fprintf(f, "MOUSE=%s\nSENSIBILIDAD=%d\n", camara ? "CAMARA" : "NADA", sens);
        for (auto &t : teclas) fprintf(f, "%s=%s\n", t.first.c_str(), t.second.c_str());
        if (fclose(f)) ok = false;
    }
    aviso = ok ? "Guardado" : "Error al guardar en la SD";
}

// Tecla numero n (0 o 1) asignada a una accion
static std::string teclaDe(const char *accion, int n) {
    for (auto &t : teclas)
        if (t.second == accion && n-- == 0) return t.first;
    return "-";
}

static void cambiar(int paso) {
    aviso = "Sin guardar";
    if (fila == NACC) { camara = !camara; return; }
    if (fila == NACC + 1) { sens += paso; if (sens < 1) sens = 1; if (sens > 30) sens = 30; return; }
    std::string vieja = teclaDe(ACC[fila], ranura);
    int i = 0;
    for (int j = 0; j < NTEC; j++) if (vieja == TEC[j]) i = j;
    // salta las teclas que ya usa otra accion
    do i = (i + paso + NTEC) % NTEC; while (i && teclas.count(TEC[i]));
    teclas.erase(vieja);
    if (i) teclas[TEC[i]] = ACC[fila];
}

static void caja(OSScreenID p, int x, int y, int w, int h, uint32_t color) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) OSScreenPutPixelEx(p, i, j, color);
}

static void dibujar(OSScreenID p) {
    char s[80];
    OSScreenClearBufferEx(p, 0x10171DFF);
    OSScreenPutFontEx(p, 0, 0, "TecMouse");
    for (int i = 0; i < 3; i++) {
        if (i == perfil) caja(p, 0, 48 + i * 48, 190, 30, 0x1F5F4AFF);
        OSScreenPutFontEx(p, 1, 2 + i * 2, PERFILES[i].nombre);
    }
    OSScreenPutFontEx(p, 18, 0, "Accion       Tecla 1      Tecla 2");
    int inicio = fila < 12 ? 0 : fila - 11;
    for (int r = 0; r < 12; r++) {
        int f = inicio + r;
        if (f == fila) caja(p, 210, 48 + r * 24, 560, 22, 0x1F5F4AFF);
        if (f < NACC) {
            std::string a = teclaDe(ACC[f], 0), b = teclaDe(ACC[f], 1);
            bool sel = f == fila;
            snprintf(s, sizeof(s), "%-11s %c%-12s%c%s", ACC[f], sel && !ranura ? '>' : ' ', a.c_str(),
                     sel && ranura ? '>' : ' ', b.c_str());
        } else if (f == NACC) snprintf(s, sizeof(s), "Mouse        %s", camara ? "CAMARA" : "NADA");
        else snprintf(s, sizeof(s), "Sensibilidad %d", sens);
        OSScreenPutFontEx(p, 18, 2 + r, s);
    }
    OSScreenPutFontEx(p, 0, 15, aviso);
    OSScreenPutFontEx(p, 0, 16, "Cruceta: elegir/cambiar  Y: tecla 1/2  L/R: juego");
    OSScreenPutFontEx(p, 0, 17, "+: guardar  -: restablecer  HOME: salir");
}

int main() {
    WHBProcInit();
    OSScreenInit();
    uint32_t n0 = OSScreenGetBufferSizeEx(SCREEN_TV), n1 = OSScreenGetBufferSizeEx(SCREEN_DRC);
    void *b0 = memalign(0x100, n0), *b1 = memalign(0x100, n1);
    if (!b0 || !b1) { WHBProcShutdown(); return 1; }
    OSScreenSetBufferEx(SCREEN_TV, b0);
    OSScreenSetBufferEx(SCREEN_DRC, b1);
    OSScreenEnableEx(SCREEN_TV, TRUE);
    OSScreenEnableEx(SCREEN_DRC, TRUE);
    cargar();
    bool redibujar = true;
    while (WHBProcIsRunning()) {
        VPADStatus v;
        VPADReadError e;
        if (VPADRead(VPAD_CHAN_0, &v, 1, &e) > 0 && v.trigger) {
            uint32_t t = v.trigger;
            if (t & VPAD_BUTTON_UP) fila = (fila + FILAS - 1) % FILAS;
            if (t & VPAD_BUTTON_DOWN) fila = (fila + 1) % FILAS;
            if (t & VPAD_BUTTON_LEFT) cambiar(-1);
            if (t & VPAD_BUTTON_RIGHT) cambiar(1);
            if (t & VPAD_BUTTON_Y) ranura = !ranura;
            if (t & (VPAD_BUTTON_L | VPAD_BUTTON_R)) {
                perfil = (perfil + ((t & VPAD_BUTTON_R) ? 1 : 2)) % 3;
                cargar();
                aviso = "";
            }
            if (t & VPAD_BUTTON_PLUS) guardar();
            if (t & VPAD_BUTTON_MINUS) { porDefecto(); aviso = "Restablecido, sin guardar"; }
            redibujar = true;
        }
        if (redibujar) {
            dibujar(SCREEN_TV);
            dibujar(SCREEN_DRC);
            DCFlushRange(b0, n0);
            DCFlushRange(b1, n1);
            OSScreenFlipBuffersEx(SCREEN_TV);
            OSScreenFlipBuffersEx(SCREEN_DRC);
            redibujar = false;
        }
    }
    OSScreenShutdown();
    free(b0);
    free(b1);
    WHBProcShutdown();
    return 0;
}

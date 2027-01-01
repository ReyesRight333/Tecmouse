// TecMouse 0.3: teclado y mouse USB como GamePad (plugin Aroma, experimental)
#include <wups.h>
#include <vpad/input.h>
#include <nsyshid/hid.h>
#include <coreinit/title.h>
#include <atomic>
#include <string.h>

WUPS_PLUGIN_NAME("TecMouse");
WUPS_PLUGIN_DESCRIPTION("Teclado y mouse como GamePad");
WUPS_PLUGIN_VERSION("0.3");
WUPS_PLUGIN_AUTHOR("usuario");
WUPS_PLUGIN_LICENSE("GPL");

#define SENS 0.06f   // sensibilidad del mouse

struct Aparato {
    uint32_t handle;
    uint8_t tipo;     // 0 libre, 1 teclado, 2 mouse
    uint32_t tam;
    alignas(64) uint8_t buf[64];
};

static Aparato aparatos[4];
static HIDClient cliente;
static std::atomic<bool> teclas[256];
static std::atomic<uint8_t> modif, clics;
static std::atomic<int> movX, movY, rueda;
static int perfil = 0;   // 0 Minecraft (F1), 1 Mario Kart 8 (F2)

static void leido(uint32_t h, int32_t err, uint8_t *b, uint32_t n, void *ctx) {
    Aparato *a = (Aparato *) ctx;
    if (err < 0 || a->tipo == 0) return;
    if (a->tipo == 1 && n >= 8) {
        modif = b[0];
        bool nuevas[256] = {};
        for (int i = 2; i < 8; i++) nuevas[b[i]] = true;
        for (int i = 4; i < 256; i++) teclas[i] = nuevas[i];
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
        for (auto &t : teclas) t = false;
        modif = 0;
        clics = 0;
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

static uint32_t minecraft() {
    uint32_t m = 0;
    if (teclas[0x2C]) m |= VPAD_BUTTON_A;          // Espacio: saltar
    if (teclas[0x14]) m |= VPAD_BUTTON_B;          // Q: soltar
    if (teclas[0x08]) m |= VPAD_BUTTON_Y;          // E: inventario
    if (teclas[0x06]) m |= VPAD_BUTTON_X;          // C: fabricar
    if (teclas[0x3E]) m |= VPAD_BUTTON_STICK_L;    // F5: camara

    // Shift mantenido como en Java: un toque al pulsar y otro al soltar
    static bool agachado = false;
    static int toque = 0;
    bool shift = (modif & 0x22) != 0;
    if (toque > 0) { if (toque > 3) m |= VPAD_BUTTON_STICK_R; toque--; }
    else if (shift != agachado) { agachado = shift; toque = 6; }
    if (clics & 1) m |= VPAD_BUTTON_ZR;            // romper
    if (clics & 2) m |= VPAD_BUTTON_ZL;            // poner

    static int pulso = 0, dir = 0;
    int w = rueda.exchange(0);
    if (w) { dir = w; pulso = 4; }
    if (pulso > 0) { pulso--; m |= dir > 0 ? VPAD_BUTTON_L : VPAD_BUTTON_R; }
    return m;
}

static uint32_t mariokart() {
    uint32_t m = 0;
    if (teclas[0x1A]) m |= VPAD_BUTTON_A;                    // W: acelerar
    if (teclas[0x16]) m |= VPAD_BUTTON_B;                    // S: frenar
    if (teclas[0x2C] || (clics & 2)) m |= VPAD_BUTTON_R;     // derrapar
    if ((clics & 1) || (modif & 0x22)) m |= VPAD_BUTTON_ZL;  // objeto
    if (teclas[0x08]) m |= VPAD_BUTTON_X;                    // E: mirar atras
    if (teclas[0x28]) m |= VPAD_BUTTON_A;                    // Enter: aceptar
    return m;
}

DECL_FUNCTION(int32_t, VPADRead, VPADChan chan, VPADStatus *buf, uint32_t count, VPADReadError *error) {
    int32_t r = real_VPADRead(chan, buf, count, error);
    if (chan != VPAD_CHAN_0 || r <= 0 || !buf) return r;

    if (teclas[0x3A]) perfil = 0;                  // F1
    if (teclas[0x3B]) perfil = 1;                  // F2

    uint32_t m = perfil == 0 ? minecraft() : mariokart();
    if (teclas[0x29]) m |= VPAD_BUTTON_PLUS;       // Esc
    if (teclas[0x2B]) m |= VPAD_BUTTON_MINUS;      // Tab
    if (teclas[0x2A]) m |= VPAD_BUTTON_B;          // Borrar
    if (teclas[0x4F]) m |= VPAD_BUTTON_RIGHT;
    if (teclas[0x50]) m |= VPAD_BUTTON_LEFT;
    if (teclas[0x51]) m |= VPAD_BUTTON_DOWN;
    if (teclas[0x52]) m |= VPAD_BUTTON_UP;

    static uint32_t antes = 0;
    buf[0].hold |= m;
    buf[0].trigger |= m & ~antes;
    buf[0].release |= antes & ~m;
    antes = m;

    if (teclas[0x04]) buf[0].leftStick.x = -1.0f;  // A
    if (teclas[0x07]) buf[0].leftStick.x = 1.0f;   // D

    float x = movX.exchange(0) * SENS, y = -movY.exchange(0) * SENS;
    if (perfil == 0) {
        if (teclas[0x1A]) buf[0].leftStick.y = 1.0f;   // W
        if (teclas[0x16]) buf[0].leftStick.y = -1.0f;  // S

        // Ctrl + W: correr (imita el doble toque hacia adelante)
        static int carrera = 0;
        static bool ctrlAntes = false;
        bool ctrl = (modif & 0x11) != 0;
        if (ctrl && !ctrlAntes && teclas[0x1A]) carrera = 12;
        ctrlAntes = ctrl;
        if (carrera > 0) {
            buf[0].leftStick.y = (carrera > 8 || (carrera <= 4)) ? 0.0f : 1.0f;
            carrera--;
        }
        if (x != 0) buf[0].rightStick.x = x > 1 ? 1 : x < -1 ? -1 : x;
        if (y != 0) buf[0].rightStick.y = y > 1 ? 1 : y < -1 ? -1 : y;
    }
    return r;
}
WUPS_MUST_REPLACE(VPADRead, WUPS_LOADER_LIBRARY_VPAD, VPADRead);

ON_APPLICATION_START() {
    for (auto &a : aparatos) a.tipo = 0;
    for (auto &t : teclas) t = false;
    modif = 0;
    clics = 0;
    rueda = 0;
    uint64_t id = OSGetTitleID();   // Mario Kart 8: JPN, USA, EUR
    perfil = (id == 0x000500001010EB00ULL || id == 0x000500001010EC00ULL ||
              id == 0x000500001010ED00ULL) ? 1 : 0;
    HIDSetup();
    HIDAddClient(&cliente, conectado);
}

ON_APPLICATION_REQUESTS_EXIT() {
    HIDDelClient(&cliente);
    HIDTeardown();
}

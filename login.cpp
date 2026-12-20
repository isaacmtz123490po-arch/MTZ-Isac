// Termux Login System v2
// - Clave con hash SHA-256 + sal (nunca en texto plano)
// - Entrada oculta, bloqueo progresivo, ignora Ctrl+C / Ctrl+Z
// - Panel con memoria persistente (notas): añadir, listar, editar, borrar
// - Si se invoca como "mem" (enlace simbólico) abre solo la memoria
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <csignal>
#include <libgen.h>
#include <unistd.h>
#include <termios.h>
#include <sys/stat.h>
using namespace std;

// ---------- Colores ----------
#define RST "\033[0m"
#define DIM "\033[2m"
#define BLD "\033[1m"
#define RED "\033[31m"
#define GRN "\033[32m"
#define YEL "\033[33m"
#define CYN "\033[36m"
#define MAG "\033[35m"

// ---------- SHA-256 ----------
static string sha256hex(const string& s) {
  static const uint32_t k[64] = {
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                   0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  vector<uint8_t> m(s.begin(), s.end());
  uint64_t bits = (uint64_t)s.size() * 8;
  m.push_back(0x80);
  while (m.size() % 64 != 56) m.push_back(0);
  for (int i = 7; i >= 0; i--) m.push_back((bits >> (i * 8)) & 0xff);
  auto rotr = [](uint32_t x, int n) { return (x >> n) | (x << (32 - n)); };
  for (size_t off = 0; off < m.size(); off += 64) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++)
      w[i] = (uint32_t)m[off+i*4] << 24 | (uint32_t)m[off+i*4+1] << 16 |
             (uint32_t)m[off+i*4+2] << 8 | (uint32_t)m[off+i*4+3];
    for (int i = 16; i < 64; i++) {
      uint32_t s0 = rotr(w[i-15],7) ^ rotr(w[i-15],18) ^ (w[i-15] >> 3);
      uint32_t s1 = rotr(w[i-2],17) ^ rotr(w[i-2],19) ^ (w[i-2] >> 10);
      w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
    for (int i = 0; i < 64; i++) {
      uint32_t S1 = rotr(e,6) ^ rotr(e,11) ^ rotr(e,25);
      uint32_t ch = (e & f) ^ (~e & g);
      uint32_t t1 = hh + S1 + ch + k[i] + w[i];
      uint32_t S0 = rotr(a,2) ^ rotr(a,13) ^ rotr(a,22);
      uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
      uint32_t t2 = S0 + mj;
      hh=g; g=f; f=e; e=d+t1; d=c; c=b; b=a; a=t1+t2;
    }
    h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d; h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=hh;
  }
  static const char* hex = "0123456789abcdef";
  string out;
  for (int i = 0; i < 8; i++)
    for (int j = 7; j >= 0; j--) out += hex[(h[i] >> (j * 4)) & 0xf];
  return out;
}

static string hashPass(const string& salt, const string& pass) {
  string h = sha256hex(salt + pass);
  for (int i = 0; i < 10000; i++) h = sha256hex(h + salt + pass);
  return h;
}

static string randomSalt() {
  unsigned char b[16] = {0};
  FILE* f = fopen("/dev/urandom", "rb");
  if (f) { if (fread(b, 1, 16, f) != 16) { /* usa ceros mezclados con la hora */ } fclose(f); }
  b[0] ^= (unsigned char)time(nullptr);
  static const char* hex = "0123456789abcdef";
  string s;
  for (int i = 0; i < 16; i++) { s += hex[b[i] >> 4]; s += hex[b[i] & 15]; }
  return s;
}

// ---------- Rutas ----------
static string baseDir() {
  const char* home = getenv("HOME");
  return string(home ? home : ".") + "/.termux-login";
}
static string cfgPath() { return baseDir() + "/config"; }
static string memPath() { return baseDir() + "/memoria.txt"; }

static void ensureDir() {
  mkdir(baseDir().c_str(), 0700);
  chmod(baseDir().c_str(), 0700);
}

// ---------- UI ----------
static const int W = 46;

static void clearScreen() { cout << "\033[2J\033[H"; }

static void line(const string& l, const char* c = CYN) {
  cout << c << l << RST << "\n";
}
static string rep(const string& s, int n) { string r; while (n-- > 0) r += s; return r; }

static void boxTop()  { cout << CYN << "  ╭" << rep("─", W) << "╮" << RST << "\n"; }
static void boxBot()  { cout << CYN << "  ╰" << rep("─", W) << "╯" << RST << "\n"; }
static void boxSep()  { cout << CYN << "  ├" << rep("─", W) << "┤" << RST << "\n"; }
// Fila centrada; "visible" es el largo real sin códigos de color
static void boxRow(const string& txt, int visible, bool center = true) {
  int pad = W - visible;
  if (pad < 0) pad = 0;
  int left = center ? pad / 2 : 1;
  int right = pad - left;
  cout << CYN << "  │" << RST << string(left, ' ') << txt << string(right, ' ')
       << CYN << "│" << RST << "\n";
}

static void banner(const string& subtitulo) {
  clearScreen();
  cout << "\n";
  boxTop();
  boxRow(string(BLD MAG) + "T E R M U X   L O G I N" + RST, 23);
  boxRow(string(DIM) + subtitulo + RST, (int)subtitulo.size());
  boxBot();
  cout << "\n";
}

static string nowStr() {
  time_t t = time(nullptr);
  char buf[64];
  strftime(buf, sizeof buf, "%d/%m/%Y %H:%M", localtime(&t));
  return buf;
}

// ---------- Entrada ----------
static bool readHidden(const string& prompt, string& out) {
  cout << prompt << flush;
  bool tty = isatty(STDIN_FILENO);
  termios oldt{};
  if (tty) {
    tcgetattr(STDIN_FILENO, &oldt);
    termios t = oldt;
    t.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
  }
  bool ok = (bool)getline(cin, out);
  if (tty) { tcsetattr(STDIN_FILENO, TCSANOW, &oldt); cout << "\n"; }
  return ok;
}

static bool readLine(const string& prompt, string& out) {
  cout << prompt << flush;
  return (bool)getline(cin, out);
}

static string clean(string s) {
  for (char& c : s) if (c == '\t' || c == '\r') c = ' ';
  size_t a = s.find_first_not_of(' ');
  if (a == string::npos) return "";
  size_t b = s.find_last_not_of(' ');
  return s.substr(a, b - a + 1);
}

// ---------- Memoria persistente ----------
struct Nota { string fecha, texto; };

static vector<Nota> cargarNotas() {
  vector<Nota> v;
  ifstream f(memPath());
  string l;
  while (getline(f, l)) {
    size_t p = l.find('\t');
    if (p == string::npos) continue;
    v.push_back({l.substr(0, p), l.substr(p + 1)});
  }
  return v;
}

static void guardarNotas(const vector<Nota>& v) {
  ensureDir();
  string tmp = memPath() + ".tmp";
  {
    ofstream f(tmp, ios::trunc);
    for (auto& n : v) f << n.fecha << '\t' << n.texto << '\n';
  }
  chmod(tmp.c_str(), 0600);
  rename(tmp.c_str(), memPath().c_str());  // escritura atómica
}

static void listarNotas(const vector<Nota>& v) {
  if (v.empty()) { cout << DIM << "   (memoria vacía)" << RST << "\n"; return; }
  for (size_t i = 0; i < v.size(); i++)
    cout << YEL << "  " << (i + 1) << RST << DIM << " · " << v[i].fecha << RST
         << "\n     " << v[i].texto << "\n";
}

static bool indice(const string& arg, size_t n, size_t& idx) {
  try {
    int k = stoi(arg);
    if (k < 1 || (size_t)k > n) return false;
    idx = (size_t)k - 1;
    return true;
  } catch (...) { return false; }
}

static void gestorMemoria() {
  string msg;
  while (true) {
    banner("memoria persistente");
    auto notas = cargarNotas();
    listarNotas(notas);
    cout << "\n";
    line("  a <texto>   añadir     e N <texto>  editar", DIM);
    line("  d N         borrar     c            borrar todo", DIM);
    line("  q           salir", DIM);
    if (!msg.empty()) cout << "\n  " << GRN << msg << RST << "\n";
    msg.clear();
    string in;
    if (!readLine(string("\n  ") + MAG + "mem" + RST + " › ", in)) return;
    in = clean(in);
    if (in.empty()) continue;
    char cmd = in[0];
    string rest = clean(in.substr(1));
    if (cmd == 'q') return;
    if (cmd == 'a') {
      if (rest.empty() && !readLine("  texto: ", rest)) return;
      rest = clean(rest);
      if (rest.empty()) { msg = "Nada que guardar."; continue; }
      notas.push_back({nowStr(), rest});
      guardarNotas(notas);
      msg = "Guardado.";
    } else if (cmd == 'd' || cmd == 'e') {
      size_t sp = rest.find(' ');
      string num = rest.substr(0, sp);
      string txt = sp == string::npos ? "" : clean(rest.substr(sp + 1));
      size_t idx;
      if (!indice(num, notas.size(), idx)) { msg = "Número no válido."; continue; }
      if (cmd == 'd') {
        notas.erase(notas.begin() + idx);
        guardarNotas(notas);
        msg = "Borrado.";
      } else {
        if (txt.empty()) {
          cout << DIM << "  actual: " << notas[idx].texto << RST << "\n";
          if (!readLine("  nuevo texto: ", txt)) return;
          txt = clean(txt);
        }
        if (txt.empty()) { msg = "Sin cambios."; continue; }
        notas[idx].texto = txt;
        notas[idx].fecha = nowStr() + " (editado)";
        guardarNotas(notas);
        msg = "Actualizado.";
      }
    } else if (cmd == 'c') {
      string ok;
      if (!readLine("  ¿Borrar TODO? escribe 'si': ", ok)) return;
      if (clean(ok) == "si") { guardarNotas({}); msg = "Memoria vaciada."; }
      else msg = "Cancelado.";
    } else {
      msg = "Comando desconocido.";
    }
  }
}

// ---------- Clave ----------
static bool cargarClave(string& salt, string& hash) {
  ifstream f(cfgPath());
  return (bool)(f >> salt >> hash);
}

static void guardarClave(const string& pass) {
  ensureDir();
  string salt = randomSalt();
  ofstream f(cfgPath(), ios::trunc);
  f << salt << "\n" << hashPass(salt, pass) << "\n";
  f.close();
  chmod(cfgPath().c_str(), 0600);
}

static bool iguales(const string& a, const string& b) {
  if (a.size() != b.size()) return false;
  unsigned char d = 0;
  for (size_t i = 0; i < a.size(); i++) d |= a[i] ^ b[i];
  return d == 0;
}

// Devuelve false si se cancela (EOF)
static bool crearClave() {
  banner("primer uso · crea tu clave");
  while (true) {
    string p1, p2;
    if (!readHidden("   Nueva clave (mín. 4): ", p1)) return false;
    if (p1.size() < 4) { cout << RED << "   Muy corta." << RST << "\n"; continue; }
    if (!readHidden("   Repite la clave:      ", p2)) return false;
    if (p1 != p2) { cout << RED << "   No coinciden." << RST << "\n"; continue; }
    guardarClave(p1);
    cout << GRN << "\n   Clave guardada." << RST << "\n";
    sleep(1);
    return true;
  }
}

static bool verificar() {
  string salt, hash;
  if (!cargarClave(salt, hash)) return crearClave();
  const int MAX = 5;
  for (int i = 1; i <= MAX; i++) {
    banner("acceso protegido");
    boxTop();
    boxRow(string(DIM) + "usuario" + RST + "   " + BLD + "masterplan" + RST, 20);
    boxBot();
    cout << "\n";
    if (i > 1)
      cout << RED << "   Clave incorrecta (" << (i - 1) << "/" << MAX << ")" << RST << "\n";
    string p;
    if (!readHidden(string("   ") + YEL + "Clave" + RST + " › ", p)) return false;
    if (iguales(hashPass(salt, p), hash)) return true;
    int espera = i * 2;
    cout << RED << "   Espera " << espera << "s..." << RST << "\n";
    sleep(espera);
  }
  return false;
}

static void cambiarClave() {
  string salt, hash, p;
  if (!cargarClave(salt, hash)) return;
  if (!readHidden("   Clave actual: ", p)) return;
  if (!iguales(hashPass(salt, p), hash)) {
    cout << RED << "   Incorrecta." << RST << "\n"; sleep(1); return;
  }
  crearClave();
}

// ---------- Panel ----------
static void panel() {
  while (true) {
    banner("sesión iniciada");
    auto notas = cargarNotas();
    boxTop();
    boxRow(string(GRN) + "Bienvenido, masterplan" + RST, 22);
    boxRow(string(DIM) + nowStr() + RST, (int)nowStr().size());
    boxSep();
    string cnt = "Notas en memoria: " + to_string(notas.size());
    boxRow(cnt, (int)cnt.size(), false);
    size_t ini = notas.size() > 3 ? notas.size() - 3 : 0;
    for (size_t i = ini; i < notas.size(); i++) {
      string t = notas[i].texto;
      if ((int)t.size() > W - 6) t = t.substr(0, W - 9) + "...";
      boxRow(string(DIM) + "· " + RST + t, (int)t.size() + 2, false);
    }
    boxBot();
    cout << "\n";
    line("   [Enter] terminal   [m] memoria   [p] cambiar clave", DIM);
    string in;
    if (!readLine(string("\n   ") + MAG + "›" + RST + " ", in)) return;
    in = clean(in);
    if (in.empty()) { clearScreen(); return; }
    if (in == "m") gestorMemoria();
    else if (in == "p") cambiarClave();
  }
}

int main(int argc, char** argv) {
  ensureDir();
  string prog = basename(argv[0]);
  if (prog == "mem" || (argc > 1 && string(argv[1]) == "mem")) {
    gestorMemoria();
    clearScreen();
    return 0;
  }
  signal(SIGINT, SIG_IGN);
  signal(SIGQUIT, SIG_IGN);
  signal(SIGTSTP, SIG_IGN);
  if (!verificar()) {
    cout << RED << "\n   Acceso denegado." << RST << "\n";
    sleep(1);
    return 1;
  }
  panel();
  return 0;
}

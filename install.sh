#!/data/data/com.termux/files/usr/bin/bash
# ─────────────────────────────────────────────
#  TERMUX LOGIN SYSTEM  ·  por Isaac MTZ
# ─────────────────────────────────────────────
#  bash install.sh              -> instala
#  bash install.sh --list       -> proyectos instalados
#  regresar                     -> restaura todo (o: bash install.sh --uninstall)
set -e

# ── Datos del autor (rellena tus redes; deja "" las que no uses) ──
AUTOR="Isaac MTZ"
INSTAGRAM=""
TIKTOK=""
YOUTUBE=""
TELEGRAM=""
GITHUB=""
FACEBOOK=""
X_TWITTER=""

PREFIX="${PREFIX:-/data/data/com.termux/files/usr}"
ETC="$PREFIX/etc"
DIR="$HOME/.termux-login"
BACKUP="$DIR/backup-termux-login.sh"
REGISTRO="$DIR/proyectos.txt"
PROYECTO="termux-login"

mostrar_autor() {
  echo ""
  echo "  ╭──────────────────────────────────────────╮"
  printf "  │  %-40s│\n" "TERMUX LOGIN SYSTEM"
  printf "  │  %-40s│\n" "Creado por $AUTOR"
  echo "  ├──────────────────────────────────────────┤"
  printf "  │  %-40s│\n" "Sígueme en mis redes:"
  [ -n "$INSTAGRAM" ] && printf "  │  %-40s│\n" "Instagram  $INSTAGRAM"
  [ -n "$TIKTOK" ]    && printf "  │  %-40s│\n" "TikTok     $TIKTOK"
  [ -n "$YOUTUBE" ]   && printf "  │  %-40s│\n" "YouTube    $YOUTUBE"
  [ -n "$TELEGRAM" ]  && printf "  │  %-40s│\n" "Telegram   $TELEGRAM"
  [ -n "$GITHUB" ]    && printf "  │  %-40s│\n" "GitHub     $GITHUB"
  [ -n "$FACEBOOK" ]  && printf "  │  %-40s│\n" "Facebook   $FACEBOOK"
  [ -n "$X_TWITTER" ] && printf "  │  %-40s│\n" "X          $X_TWITTER"
  echo "  ╰──────────────────────────────────────────╯"
  echo ""
}

if [ "$1" = "--list" ]; then
  mostrar_autor
  echo "Proyectos instalados:"
  [ -f "$REGISTRO" ] && cat "$REGISTRO" || echo "  (ninguno)"
  exit 0
fi

if [ "$1" = "--uninstall" ]; then
  mostrar_autor
  if [ -f "$BACKUP" ]; then
    cp "$BACKUP" "$ETC/termux-login.sh"
  else
    rm -f "$ETC/termux-login.sh"
  fi
  rm -f "$PREFIX/bin/mem" "$PREFIX/bin/regresar"
  echo "$(date '+%d/%m/%Y %H:%M') | $PROYECTO | DESINSTALADO" >> "$REGISTRO" 2>/dev/null || true
  echo "Todo restaurado. Tus notas y proyectos siguen en $DIR"
  exit 0
fi

mostrar_autor
SRC="$(cd "$(dirname "$0")" && pwd)"

command -v clang++ >/dev/null 2>&1 || pkg install -y clang

mkdir -p "$DIR"
chmod 700 "$DIR"

# Compilar primero: si falla, no se toca tu login actual
clang++ -O2 -std=c++17 -o "$DIR/login" "$SRC/login.cpp"

# Copia de seguridad del script original (solo la primera vez)
if [ -f "$ETC/termux-login.sh" ] && [ ! -f "$BACKUP" ]; then
  cp "$ETC/termux-login.sh" "$BACKUP"
fi

cp "$SRC/termux-login.sh" "$ETC/termux-login.sh"

# Guardar el instalador y la fuente para poder regresar / reinstalar
[ "$0" -ef "$DIR/install.sh" ] || cp "$0" "$DIR/install.sh"
cp "$SRC/login.cpp" "$DIR/login.cpp"
cp "$SRC/termux-login.sh" "$DIR/termux-login.sh"

# Comandos: mem (memoria) y regresar (restaura todo)
ln -sf "$DIR/login" "$PREFIX/bin/mem"
cat > "$PREFIX/bin/regresar" <<REG
#!/data/data/com.termux/files/usr/bin/bash
bash "$DIR/install.sh" --uninstall
REG
chmod +x "$PREFIX/bin/regresar"

# Registrar el proyecto instalado
echo "$(date '+%d/%m/%Y %H:%M') | $PROYECTO | INSTALADO" >> "$REGISTRO"

echo "Listo. Abre una sesión nueva de Termux para crear tu clave."
echo "  mem       -> abrir tu memoria"
echo "  regresar  -> volver a como estaba antes"

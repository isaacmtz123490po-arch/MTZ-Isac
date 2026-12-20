##
## Script ejecutado por Termux (login) antes de abrir el shell.
## Si el login falla o se cancela, se cierra la sesión.
##
LOGIN_BIN="$HOME/.termux-login/login"

# Si el binario no existe, NO bloquear (evita quedarte fuera)
if [ -x "$LOGIN_BIN" ]; then
  "$LOGIN_BIN" || exit 1
fi

# Control Remoto de IA para `VSMN-Player` (Telegram ↔ `tmux` + Tailscale)

> Guía práctica adaptada desde `https://share.gemini.google/mtDbmgmchQCe` para operar `VSMN-Player` desde el móvil fuera de casa con impacto mínimo en CPU/VRAM y batería.

---

## 1. Arquitectura en 3 capas

| Capa | Herramienta | Rol en `VSMN-Player` |
| --- | --- | --- |
| **Persistencia y rescate** | `tmux` + Tailscale + SSH | Mantiene viva la sesión de `agy` / Gemini CLI / `./run_agent.sh` aunque cierres VS Code o pierdas cobertura. Tailscale apagado en móvil salvo emergencia. |
| **Control diario (móvil)** | Bot Telegram (`python-telegram-bot`) | Recibe prompts por texto o **dictado del teclado del móvil** (0% CPU/VRAM en portátil). Lista blanca estricta por `TELEGRAM_USER_ID`. |
| **Ejecución** | `tmux send-keys` / `capture-pane` | Inyecta prompts en la sesión `vsmn` y devuelve las últimas líneas limpias de códigos ANSI + botones inline (`Ver estado`, `Ctrl+C`, `Confirmar git push`). |

---

## 2. Requisitos previos

1. **`tmux`** instalado en Linux (`sudo apt install -y tmux`).
2. **Bot de Telegram** creado con `@BotFather` (obtener `TELEGRAM_BOT_TOKEN`).
3. **Tu ID numérico** de Telegram vía `@userinfobot` (`TELEGRAM_USER_ID`).
4. *(Opcional, plan B)* **Tailscale + OpenSSH** en PC y móvil para acceso SSH de emergencia sin abrir puertos en el router.

---

## 3. Instalación del puente `~/tg-tmux-bridge/`

> Mantener fuera del repo `VSMN-Player` para no mezclar credenciales ni código de infraestructura personal con el proyecto C++.

```bash
mkdir -p ~/tg-tmux-bridge && cd ~/tg-tmux-bridge
python3 -m venv .venv
source .venv/bin/activate
pip install python-telegram-bot python-dotenv
```

### 3.1 Archivo `~/tg-tmux-bridge/.env` (permisos `600`, nunca en Git)

```env
TELEGRAM_BOT_TOKEN=tu_token_de_botfather
TELEGRAM_USER_ID=tu_id_numerico_de_telegram
TMUX_SESSION=vsmn
```

```bash
chmod 600 ~/tg-tmux-bridge/.env
```

### 3.2 Script `~/tg-tmux-bridge/bot.py`

```python
import os
import re
import subprocess
from dotenv import load_dotenv
from telegram import Update, InlineKeyboardButton, InlineKeyboardMarkup
from telegram.ext import (
    ApplicationBuilder,
    CommandHandler,
    MessageHandler,
    CallbackQueryHandler,
    ContextTypes,
    filters,
)

load_dotenv()
TOKEN = os.environ["TELEGRAM_BOT_TOKEN"]
ALLOWED_USER_ID = int(os.environ["TELEGRAM_USER_ID"])
TMUX_SESSION = os.getenv("TMUX_SESSION", "vsmn")

ANSI_ESCAPE = re.compile(r"\x1B(?:[@-Z\\-_]|\[[0-?]*[ -/]*[@-~])")


def is_authorized(user_id: int) -> bool:
    return user_id == ALLOWED_USER_ID


def read_tmux_tail(lines: int = 40) -> str:
    result = subprocess.run(
        ["tmux", "capture-pane", "-pt", TMUX_SESSION, "-S", f"-{lines}"],
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        return f"Error leyendo tmux '{TMUX_SESSION}': {result.stderr.strip()}"
    clean = ANSI_ESCAPE.sub("", result.stdout).strip()
    return clean[-3500:] if clean else "(Pantalla vacía)"


def send_to_tmux(text: str) -> None:
    subprocess.run(["tmux", "send-keys", "-t", TMUX_SESSION, "-l", text], check=False)
    subprocess.run(["tmux", "send-keys", "-t", TMUX_SESSION, "Enter"], check=False)


def action_keyboard() -> InlineKeyboardMarkup:
    return InlineKeyboardMarkup([
        [
            InlineKeyboardButton("🔄 Ver estado", callback_data="status"),
            InlineKeyboardButton("⏹ Ctrl+C", callback_data="ctrl_c"),
        ],
        [
            InlineKeyboardButton("🚀 Confirmar git push", callback_data="ask_push"),
        ],
    ])


async def start(update: Update, context: ContextTypes.DEFAULT_TYPE):
    if not is_authorized(update.effective_user.id):
        return
    await update.message.reply_text(
        f"Conectado a la sesión tmux `{TMUX_SESSION}`.\n"
        "Escribe o dicta con el teclado del móvil para enviar prompts a la terminal.",
        reply_markup=action_keyboard(),
        parse_mode="Markdown",
    )


async def handle_prompt(update: Update, context: ContextTypes.DEFAULT_TYPE):
    if not is_authorized(update.effective_user.id):
        return
    prompt = update.message.text.strip()
    send_to_tmux(prompt)
    await update.message.reply_text("Enviado a la terminal.", reply_markup=action_keyboard())


async def handle_buttons(update: Update, context: ContextTypes.DEFAULT_TYPE):
    query = update.callback_query
    if not is_authorized(query.from_user.id):
        await query.answer("No autorizado", show_alert=True)
        return
    await query.answer()

    if query.data == "status":
        output = read_tmux_tail(40)
        await query.message.reply_text(
            f"```\n{output}\n```",
            parse_mode="Markdown",
            reply_markup=action_keyboard(),
        )
    elif query.data == "ctrl_c":
        subprocess.run(["tmux", "send-keys", "-t", TMUX_SESSION, "C-c"], check=False)
        await query.message.reply_text("Señal Ctrl+C enviada.", reply_markup=action_keyboard())
    elif query.data == "ask_push":
        confirm_kb = InlineKeyboardMarkup([
            [
                InlineKeyboardButton("✅ Sí, hacer git push", callback_data="do_push"),
                InlineKeyboardButton("❌ Cancelar", callback_data="status"),
            ]
        ])
        await query.message.reply_text(
            "¿Confirmas ejecutar `git push` en la sesión activa?",
            reply_markup=confirm_kb,
            parse_mode="Markdown",
        )
    elif query.data == "do_push":
        send_to_tmux("git push")
        await query.message.reply_text("Comando `git push` enviado.", reply_markup=action_keyboard())


if __name__ == "__main__":
    app = ApplicationBuilder().token(TOKEN).build()
    app.add_handler(CommandHandler("start", start))
    app.add_handler(MessageHandler(filters.TEXT & ~filters.COMMAND, handle_prompt))
    app.add_handler(CallbackQueryHandler(handle_buttons))
    app.run_polling()
```

---

## 4. Arranque diario con `VSMN-Player`

1. **Antes de salir de casa** (abre sesión persistente en el repo):
   ```bash
   cd /home/sergio/vscode/VSMN-Player
   tmux new -s vsmn
   ```
   Dentro de `tmux`, lanza tu sesión de Antigravity / Gemini CLI.
2. **Arranca el bot** (en otra terminal o servicio `systemd --user`):
   ```bash
   cd ~/tg-tmux-bridge && source .venv/bin/activate
   python bot.py
   ```
3. **Desde el móvil:** abre Telegram, envía `/start`, usa el **micrófono del teclado** para dictar prompts (ej. `"/grill-me #104"` o `"aprobado y delegado"`), y pulsa **🔄 Ver estado** para leer salida sin códigos ANSI.

---

## 5. Servicio `systemd --user` (opcional, para que no muera al cerrar VS Code)

Crear `~/.config/systemd/user/tg-tmux-bridge.service`:

```ini
[Unit]
Description=Telegram to tmux bridge for VSMN-Player
After=network-online.target

[Service]
WorkingDirectory=%h/tg-tmux-bridge
ExecStart=%h/tg-tmux-bridge/.venv/bin/python %h/tg-tmux-bridge/bot.py
Restart=on-failure
RestartSec=5

[Install]
WantedBy=default.target
```

Activar:
```bash
systemctl --user daemon-reload
systemctl --user enable --now tg-tmux-bridge.service
systemctl --user status tg-tmux-bridge.service
```

---

## 6. Guardrails de seguridad y hardware (portátil 24/7)

- **Rama segura:** trabajar siempre en `develop` o `feat/ia-wip`; nunca permitir `git push --force` ni tocar `main` desde remoto.
- **Cero coste de voz en portátil:** usar dictado del teclado del móvil (Gboard/iOS) en lugar de `faster-whisper` local.
- **Batería 24/7:** limitar carga máxima al **60%–80%** en BIOS/UEFI o `tlp` (`charge_control_end_threshold`).
- **Ventilación:** base elevada y tapa abierta si la ventilación sale por teclado/bisagra.
- **Móvil:** mantener Tailscale desconectado durante el día; activarlo solo para SSH de emergencia (`tmux attach -t vsmn`).

#!/usr/bin/env bash
# Cats M.S Setup — instala dependencias de ejecución usando el gestor del sistema.
# Nunca solicita ni almacena la contraseña: pkexec/Polkit gestiona la autorización.
set -Eeuo pipefail

APP_NAME="Cats M.S"
SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"

notify() {
    local title="$1" message="$2"
    if command -v zenity >/dev/null 2>&1; then
        zenity --info --title="$title" --text="$message" 2>/dev/null || true
    elif command -v kdialog >/dev/null 2>&1; then
        kdialog --title "$title" --msgbox "$message" 2>/dev/null || true
    else
        printf '\n%s\n%s\n\n' "$title" "$message"
    fi
}

error_box() {
    local message="$1"
    if command -v zenity >/dev/null 2>&1; then
        zenity --error --title="$APP_NAME Setup" --text="$message" 2>/dev/null || true
    elif command -v kdialog >/dev/null 2>&1; then
        kdialog --title "$APP_NAME Setup" --error "$message" 2>/dev/null || true
    else
        printf 'ERROR: %s\n' "$message" >&2
    fi
}

ask_to_install() {
    local message="$1"
    if command -v zenity >/dev/null 2>&1; then
        zenity --question --title="$APP_NAME Setup" --width=430 \
            --text="$message" --ok-label="Instalar" --cancel-label="Ahora no"
    elif command -v kdialog >/dev/null 2>&1; then
        kdialog --title "$APP_NAME Setup" --yesno "$message" --yes-label "Instalar" --no-label "Ahora no"
    else
        printf '%s\n' "$message"
        read -r -p '¿Instalar dependencias? [s/N] ' answer
        [[ "$answer" =~ ^([sS]|[sS][iI])$ ]]
    fi
}

run_privileged() {
    if command -v pkexec >/dev/null 2>&1; then
        pkexec "$@"
    elif [[ -t 0 ]] && command -v sudo >/dev/null 2>&1; then
        printf 'No se encontró pkexec. Se usará sudo en esta terminal.\n'
        sudo "$@"
    else
        error_box "Este sistema no tiene pkexec disponible. Instala Polkit o ejecuta este instalador desde una terminal con sudo."
        return 1
    fi
}

find_app() {
    local candidates=(
        "$PROJECT_ROOT/build/cats-ms"
        "$PROJECT_ROOT/cats-ms"
        "$SCRIPT_DIR/cats-ms"
        "$SCRIPT_DIR/../bin/cats-ms"
        "$HOME/.local/bin/cats-ms"
        "/usr/local/bin/cats-ms"
        "/usr/bin/cats-ms"
    )
    local candidate
    for candidate in "${candidates[@]}"; do
        if [[ -x "$candidate" && ! -d "$candidate" ]]; then
            printf '%s\n' "$candidate"
            return 0
        fi
    done
    return 1
}

if [[ ! -r /etc/os-release ]]; then
    error_box "No se pudo identificar la distribución Linux: falta /etc/os-release."
    exit 1
fi
# shellcheck disable=SC1091
. /etc/os-release
DISTRO_ID="${ID,,}"
DISTRO_LIKE="${ID_LIKE,,}"

INSTALL_COMMAND=()
PACKAGES=()
case "$DISTRO_ID" in
    cachyos|arch|endeavouros|manjaro)
        INSTALL_COMMAND=(/usr/bin/pacman -S --needed --noconfirm)
        PACKAGES=(qt6-base qt6-declarative gstreamer gst-plugins-base gst-plugins-good gst-plugins-bad gst-plugins-ugly gst-libav)
        ;;
    ubuntu|debian|linuxmint|pop)
        INSTALL_COMMAND=(/usr/bin/apt-get install -y)
        PACKAGES=(libqt6core6 libqt6gui6 libqt6qml6 libqt6quick6 libqt6quickcontrols2-6 \
            qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
            qml6-module-qtquick-dialogs qml6-module-qtquick-effects \
            libgstreamer1.0-0 gstreamer1.0-plugins-base gstreamer1.0-plugins-good \
            gstreamer1.0-plugins-bad gstreamer1.0-plugins-ugly gstreamer1.0-libav)
        ;;
    fedora)
        INSTALL_COMMAND=(/usr/bin/dnf install -y)
        PACKAGES=(qt6-qtbase qt6-qtdeclarative gstreamer1 gstreamer1-plugins-base \
            gstreamer1-plugins-good gstreamer1-plugins-bad-free gstreamer1-plugins-ugly \
            gstreamer1-libav)
        ;;
    opensuse*|opensuse-tumbleweed|opensuse-leap)
        INSTALL_COMMAND=(/usr/bin/zypper --non-interactive install)
        PACKAGES=(libQt6Core6 libQt6Gui6 libQt6Qml6 libQt6Quick6 libQt6QuickControls2-6 \
            qt6-declarative-imports gstreamer gstreamer-plugins-base gstreamer-plugins-good \
            gstreamer-plugins-bad gstreamer-plugins-ugly)
        ;;
    *)
        if [[ "$DISTRO_LIKE" == *arch* ]]; then
            INSTALL_COMMAND=(/usr/bin/pacman -S --needed --noconfirm)
            PACKAGES=(qt6-base qt6-declarative gstreamer gst-plugins-base gst-plugins-good gst-plugins-bad gst-plugins-ugly gst-libav)
        elif [[ "$DISTRO_LIKE" == *debian* ]]; then
            INSTALL_COMMAND=(/usr/bin/apt-get install -y)
            PACKAGES=(libqt6core6 libqt6gui6 libqt6qml6 libqt6quick6 libqt6quickcontrols2-6 \
                qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-layouts \
                qml6-module-qtquick-dialogs qml6-module-qtquick-effects \
                libgstreamer1.0-0 gstreamer1.0-plugins-base gstreamer1.0-plugins-good \
                gstreamer1.0-plugins-bad gstreamer1.0-plugins-ugly gstreamer1.0-libav)
        elif [[ "$DISTRO_LIKE" == *fedora* || "$DISTRO_LIKE" == *rhel* ]]; then
            INSTALL_COMMAND=(/usr/bin/dnf install -y)
            PACKAGES=(qt6-qtbase qt6-qtdeclarative gstreamer1 gstreamer1-plugins-base \
                gstreamer1-plugins-good gstreamer1-plugins-bad-free gstreamer1-plugins-ugly gstreamer1-libav)
        else
            error_box "Tu distribución ($PRETTY_NAME) todavía no está soportada por el instalador automático."
            exit 1
        fi
        ;;
esac

# Comprueba que el gestor detectado realmente exista.
if [[ ! -x "${INSTALL_COMMAND[0]}" ]]; then
    error_box "No se encontró el gestor de paquetes esperado: ${INSTALL_COMMAND[0]}"
    exit 1
fi

if ! ask_to_install "Se detectó: ${PRETTY_NAME:-$DISTRO_ID}.\n\nCats M.S instalará los componentes de Qt 6 y GStreamer que necesita.\n\nEl sistema solicitará autorización mediante su diálogo seguro. No guardaremos tu contraseña."; then
    exit 0
fi

if [[ "$DISTRO_ID" == ubuntu || "$DISTRO_ID" == debian || "$DISTRO_ID" == linuxmint || "$DISTRO_ID" == pop ]]; then
    if ! run_privileged /usr/bin/apt-get update; then
        error_box "No se pudieron actualizar los índices de paquetes. No se instaló Cats M.S."
        exit 1
    fi
fi

if ! run_privileged "${INSTALL_COMMAND[@]}" "${PACKAGES[@]}"; then
    error_box "La instalación no terminó correctamente. Revisa el mensaje del gestor de paquetes e inténtalo de nuevo."
    exit 1
fi

if APP_PATH="$(find_app)"; then
    notify "$APP_NAME Setup" "¡Listo! Las dependencias están instaladas. Cats M.S se abrirá ahora."
    nohup "$APP_PATH" >/dev/null 2>&1 &
else
    notify "$APP_NAME Setup" "¡Dependencias instaladas!\n\nTodavía no encontramos el ejecutable cats-ms. Cuando el paquete de Cats M.S incluya el programa, este botón lo abrirá automáticamente."
fi

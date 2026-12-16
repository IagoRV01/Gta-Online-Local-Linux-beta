#!/usr/bin/env bash
# GTA V "instances" on the BC-250 (see docs/gta-instancias.md).
#
#   mods      (default) the game folder with every mod + the modded saves/settings
#   limpio    vanilla: mod files parked outside the game folder, its own saves/settings
#
# Commands:
#   gta-instancia.sh limpio     switch to vanilla, start GTA, and switch back to mods
#                               by itself once the game is closed
#   gta-instancia.sh mods       make sure the mods are in place, then start GTA
#   gta-instancia.sh restaurar  only put the mods back (no launch); safe at boot
#   gta-instancia.sh estado     print which instance is active
#   gta-instancia.sh solo-limpio  switch to vanilla without starting the game
#
# Switching only renames files (same btrfs volume), so it is instant and nothing is
# copied or deleted. The state is read from the disk itself, so an interrupted switch
# (reboot, crash) is finished by the next "restaurar"/"mods"/"limpio".
set -u

G="$HOME/.local/share/Steam/steamapps/common/Grand Theft Auto V"
DOCS="$HOME/.local/share/Steam/steamapps/compatdata/271590/pfx/drive_c/users/steamuser/Documents/Rockstar Games"
I="$HOME/gta-instancias"
PARK="$I/mods-aparcados"          # mod files out of the game folder while vanilla runs
DOCS_MODS="$I/documentos-mods"    # modded "GTA V" Documents folder while vanilla runs
DOCS_LIMPIO="$I/documentos-limpio" # vanilla "GTA V" Documents folder while mods run
LOG="$I/instancia.log"

# Everything Steam installs in the game folder. Anything else there is a mod.
# args.txt (-nobattleye) stays: story mode under Proton needs BattlEye off.
VANILLA="args.txt BattlEye bink2w64.dll common.rpf d3dcompiler_46.dll d3dcsx_46.dll fvad.dll
GFSDK_ShadowLib.win64.dll GFSDK_TXAA_AlphaResolve.win64.dll GFSDK_TXAA.win64.dll
GPUPerfAPIDX11-x64.dll GTA5_BE.exe GTA5.exe GTAVLanguageSelect.exe GTAVLauncher.exe
installscript_sdk.vdf installscript.vdf libcurl.dll libtox.dll NvPmApi.Core.win64.dll opus.dll
opusenc.dll PlayGTAV.exe Redistributables steam_api64.dll title.rgl update versioninfo.txt
version.txt vkd3d-proton.cache x64 XCurl.dll zlib1.dll"

mkdir -p "$I"
log() { echo "$(date '+%F %T') $*" | tee -a "$LOG"; }

is_vanilla() {
    case "$1" in x64?.rpf) return 0 ;; esac
    for v in $VANILLA; do [ "$1" = "$v" ] && return 0; done
    return 1
}

running() { pgrep -f '[G]TA5\.exe|[P]layGTAV\.exe|[G]TAVLauncher\.exe' >/dev/null; }

current() {
    if [ -d "$DOCS_MODS" ] || [ -n "$(ls -A "$PARK" 2>/dev/null)" ]; then echo limpio; else echo mods; fi
}

to_limpio() {
    running && { log "GTA is open: close it before switching"; return 1; }
    [ -d "$G" ] || { log "game folder missing: $G"; return 1; }
    mkdir -p "$PARK"
    local n=0 f
    for f in "$G"/* "$G"/.[!.]*; do
        [ -e "$f" ] || continue
        is_vanilla "$(basename "$f")" && continue
        if [ -e "$PARK/$(basename "$f")" ]; then
            log "already parked, left in place: $(basename "$f")"; continue
        fi
        mv "$f" "$PARK/" && n=$((n + 1))
    done
    if [ ! -d "$DOCS_MODS" ]; then
        if [ ! -d "$DOCS_LIMPIO" ]; then
            # First time: vanilla starts from a copy of the current saves, with the
            # graphics settings from before the FSR mod (MSAA etc.).
            cp -a "$DOCS/GTA V" "$DOCS_LIMPIO" || return 1
            [ -f "$DOCS_LIMPIO/settings.xml.bak-before-fsr" ] &&
                cp "$DOCS_LIMPIO/settings.xml.bak-before-fsr" "$DOCS_LIMPIO/settings.xml"
            log "vanilla saves/settings created from a copy of the modded ones"
        fi
        mv "$DOCS/GTA V" "$DOCS_MODS" && mv "$DOCS_LIMPIO" "$DOCS/GTA V"
    fi
    log "instance: limpio ($n mod entries parked)"
}

to_mods() {
    running && { log "GTA is open: close it before switching"; return 1; }
    local n=0 f b
    if [ -d "$PARK" ]; then
        for f in "$PARK"/* "$PARK"/.[!.]*; do
            [ -e "$f" ] || continue
            b=$(basename "$f")
            if [ -e "$G/$b" ]; then  # created while vanilla ran: keep it aside, never overwrite
                mkdir -p "$I/conflictos"
                mv "$G/$b" "$I/conflictos/$b.$(date +%s)"
                log "conflict: vanilla's $b moved to conflictos/"
            fi
            mv "$f" "$G/" && n=$((n + 1))
        done
    fi
    if [ -d "$DOCS_MODS" ]; then
        if [ -e "$DOCS_LIMPIO" ]; then
            log "both documentos-limpio and documentos-mods exist: left as is, check by hand"; return 1
        fi
        mv "$DOCS/GTA V" "$DOCS_LIMPIO" && mv "$DOCS_MODS" "$DOCS/GTA V"
    fi
    [ "$n" -gt 0 ] && log "instance: mods ($n entries back)"
    return 0
}

launch() { setsid steam steam://rungameid/271590 >/dev/null 2>&1 </dev/null & }

# Put the mods back once the vanilla game has been closed.
watch_and_restore() {
    local t=0 idle=0
    while ! running; do  # wait for Steam to start it (up to 5 min)
        sleep 5; t=$((t + 5))
        [ $t -ge 300 ] && { log "vanilla GTA never started: restoring mods"; to_mods; return; }
    done
    log "vanilla GTA is running"
    while [ $idle -lt 3 ]; do  # 3 checks in a row with no GTA process = closed
        sleep 10
        if running; then idle=0; else idle=$((idle + 1)); fi
    done
    log "vanilla GTA closed"
    to_mods
}

case "${1:-estado}" in
    limpio)
        running && { log "GTA is open: close it first"; exit 1; }
        to_limpio || exit 1
        launch
        if [ "${2:-}" = "--aqui" ]; then
            watch_and_restore
        else  # keep the watcher alive whatever started us (KDE, Sunshine, ssh)
            systemd-run --user --collect --unit="gta-instancia-$(date +%s)" "$0" limpio-vigilar >/dev/null 2>&1 ||
                setsid "$0" limpio-vigilar >/dev/null 2>&1 </dev/null &
        fi ;;
    limpio-vigilar) watch_and_restore ;;
    solo-limpio) to_limpio ;;  # switch without launching (tests)
    mods)
        to_mods || exit 1
        running || launch ;;
    restaurar) to_mods ;;
    estado)
        echo "instance: $(current)"
        running && echo "GTA is running" ;;
    *) sed -n '2,15p' "$0"; exit 2 ;;
esac

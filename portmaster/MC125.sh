#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/mc125"
cd "$GAMEDIR" || exit 1

> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

export LD_LIBRARY_PATH="$GAMEDIR/libs:${LD_LIBRARY_PATH:-}"
export SDL_GAMECONTROLLERCONFIG="${sdl_controllerconfig:-}"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-kmsdrm}"
export MC125_RENDER_SCALE="${MC125_RENDER_SCALE:-1.0}"

ASSETS_ARG=""
if [ -f "$GAMEDIR/assets/assets.zip" ]; then
  ASSETS_ARG="--assets $GAMEDIR/assets/assets.zip"
elif [ -f "$GAMEDIR/assets/minecraft.jar" ]; then
  ASSETS_ARG="--assets $GAMEDIR/assets/minecraft.jar"
fi

MODE_ARGS="play"
if [ -f "$GAMEDIR/server.txt" ]; then
  SERVER_LINE="$(head -n 1 "$GAMEDIR/server.txt" | tr -d '\r\n ')"
  if [ -n "$SERVER_LINE" ]; then
    HOST="${SERVER_LINE%%:*}"
    PORT="${SERVER_LINE##*:}"
    if [ "$PORT" = "$SERVER_LINE" ] || [ -z "$PORT" ]; then
      PORT="25565"
    fi
    MODE_ARGS="connect --host $HOST --port $PORT"
  fi
fi

$ESUDO chmod +x "$GAMEDIR/mc125_client"

pm_platform_helper "$GAMEDIR/mc125_client"
# shellcheck disable=SC2086
./mc125_client $MODE_ARGS --renderer opengl $ASSETS_ARG --saves "$GAMEDIR/saves"

pm_finish

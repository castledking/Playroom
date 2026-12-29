#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    --packaged|--example)
        profile=${PLAYROOM_USER_DIR:-$PWD}
        if [ "$1" = "--example" ]; then
            profile="$PWD/Saved/ExampleProfile"
            slots="$profile/Saved/SaveGames"
            mkdir -p "$slots"
            if [ ! -e "$slots/Playroom_1.sav" ]; then
                cp Examples/StationLoop.sav "$slots/Playroom_1.sav"
            fi
            if [ ! -e "$slots/Playroom_2.sav" ]; then
                cp Examples/Highlands.sav "$slots/Playroom_2.sav"
            fi
            if [ ! -e "$slots/Playroom_3.sav" ]; then
                cp Examples/GrandTour.sav "$slots/Playroom_3.sav"
            fi
            if [ ! -e "$slots/Playroom_4.sav" ]; then
                cp Examples/GrandTourR40.sav "$slots/Playroom_4.sav"
            fi
            if [ ! -e "$slots/Playroom_5.sav" ]; then
                cp Examples/CityExpress.sav "$slots/Playroom_5.sav"
            fi
        fi
        shift
        game="$PWD/Saved/StagedBuilds/Linux/Playroom.sh"
        if [ ! -x "$game" ]; then
            python3 Scripts/unreal.py package
        fi
        # Staging can replace the entire game directory. Keep saves outside it.
        exec "$game" "-UserDir=$profile" "$@"
        ;;
    --playtest) shift ;;
    --smoke|--script) ;;  # Backwards-compatible SDL capture and input replay
    *) exec python3 Scripts/unreal.py play "$@" ;;
esac
cmake -S . -B build -DPLAYROOM_PLAYTEST=ON -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --target playtest -j 4
exec ./build/Tools/Playtest/playtest "$@"

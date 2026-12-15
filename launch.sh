#!/usr/bin/env bash
set -u

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR" || exit 1

FORCE_REBUILD=0
if [ "${1:-}" = "--rebuild" ]; then
    FORCE_REBUILD=1
    shift
fi

# When tapped/double-clicked from a GUI file manager, there is no TTY.
# Re-launch inside an available terminal emulator so the interactive CLI is visible.
if [ -z "${SHOPPING_CART_IN_TERMINAL:-}" ] && [ ! -t 0 ] && [ ! -t 1 ] && [ "$#" -eq 0 ]; then
    if [ -n "${DISPLAY:-}" ] || [ -n "${WAYLAND_DISPLAY:-}" ] || [ "$(uname -s)" = "Darwin" ]; then
        export SHOPPING_CART_IN_TERMINAL=1
        export SHOPPING_CART_PAUSE_ON_EXIT=1
        REBUILD_ARG=""
        if [ "$FORCE_REBUILD" -eq 1 ]; then
            REBUILD_ARG="--rebuild"
        fi

        if [ "$(uname -s)" = "Darwin" ] && command -v osascript >/dev/null 2>&1; then
            osascript -e "tell application \"Terminal\" to do script \"cd '$SCRIPT_DIR' && SHOPPING_CART_IN_TERMINAL=1 SHOPPING_CART_PAUSE_ON_EXIT=1 ./launch.sh $REBUILD_ARG\""
            exit $?
        fi

        for term in konsole x-terminal-emulator gnome-terminal xfce4-terminal mate-terminal kitty alacritty wezterm xterm; do
            if command -v "$term" >/dev/null 2>&1; then
                case "$term" in
                    konsole)
                        exec "$term" --workdir "$SCRIPT_DIR" -e "$SCRIPT_DIR/launch.sh" ${REBUILD_ARG:+"$REBUILD_ARG"}
                        ;;
                    gnome-terminal)
                        exec "$term" -- "$SCRIPT_DIR/launch.sh" ${REBUILD_ARG:+"$REBUILD_ARG"}
                        ;;
                    xfce4-terminal)
                        exec "$term" -x "$SCRIPT_DIR/launch.sh" ${REBUILD_ARG:+"$REBUILD_ARG"}
                        ;;
                    *)
                        exec "$term" -e "$SCRIPT_DIR/launch.sh" ${REBUILD_ARG:+"$REBUILD_ARG"}
                        ;;
                esac
            fi
        done
    fi
fi

pause_if_needed() {
    local code="$1"
    if [ "$code" -ne 0 ] && [ -n "${SHOPPING_CART_PAUSE_ON_EXIT:-}" ] && [ -t 0 ]; then
        printf '\nExited with status %d. Press Enter to close...' "$code"
        IFS= read -r _ || true
    fi
}

APP_BIN=""

if [ "$FORCE_REBUILD" -eq 1 ]; then
    rm -f build/shopping_cart
fi

if [ -f "Makefile" ] && command -v make >/dev/null 2>&1; then
    if ! make -s build/shopping_cart; then
        pause_if_needed 1
        exit 1
    fi
    APP_BIN="./build/shopping_cart"
elif [ "$FORCE_REBUILD" -eq 0 ] && [ -x "./build/shopping_cart" ]; then
    APP_BIN="./build/shopping_cart"
elif [ "$FORCE_REBUILD" -eq 0 ] && [ -x "./build_cmake/shopping_cart" ]; then
    APP_BIN="./build_cmake/shopping_cart"
elif command -v g++ >/dev/null 2>&1 || command -v clang++ >/dev/null 2>&1; then
    CXX_BIN="g++"
    command -v g++ >/dev/null 2>&1 || CXX_BIN="clang++"
    mkdir -p build
    echo "Building Shopping Cart Optimizer with $CXX_BIN..."
    if ! "$CXX_BIN" -std=c++17 -O2 -Wall -Wextra -Wpedantic -Iinclude \
        src/main.cpp src/dataset.cpp src/greedy_solver.cpp src/dp_solver.cpp \
        src/bnb_solver.cpp src/graph_solver.cpp src/benchmark.cpp \
        -o build/shopping_cart; then
        pause_if_needed 1
        exit 1
    fi
    APP_BIN="./build/shopping_cart"
elif command -v cmake >/dev/null 2>&1; then
    echo "Building Shopping Cart Optimizer with CMake..."
    if ! cmake -S . -B build_cmake || ! cmake --build build_cmake; then
        pause_if_needed 1
        exit 1
    fi
    APP_BIN="./build_cmake/shopping_cart"
else
    echo "Error: No C++17 compiler or build tool found (make, g++, clang++, or cmake)." >&2
    pause_if_needed 1
    exit 1
fi

"$APP_BIN" "$@"
rc=$?
pause_if_needed "$rc"
exit "$rc"

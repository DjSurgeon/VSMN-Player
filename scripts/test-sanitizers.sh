#!/bin/sh
set -eu

CONTAINER_NAME="iptv-player-dev"
TOOLCHAIN="/workspace/build/Release/generators/conan_toolchain.cmake"

run_in_container() {
  if [ ! -f /.dockerenv ] && command -v docker >/dev/null 2>&1; then
    docker start "$CONTAINER_NAME" >/dev/null
    exec docker exec -w /workspace "$CONTAINER_NAME" sh scripts/test-sanitizers.sh "$@"
  fi
}

run_sanitizer() {
  mode="$1"
  bdir="$2"
  flags="$3"
  printf '[sanitizers] Configuring %s in %s...\n' "$mode" "$bdir"
  cmake -B "$bdir" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_CXX_FLAGS="$flags" \
    -DCMAKE_EXE_LINKER_FLAGS="$flags"
  cmake --build "$bdir" -j"$(nproc)"
  printf 'leak:libdbus-1.so
leak:libSDL2-2.0.so\n' > /tmp/vsmn_lsan.supp
  SDL_AUDIODRIVER=dummy LSAN_OPTIONS="suppressions=/tmp/vsmn_lsan.supp" ctest --test-dir "$bdir" --output-on-failure
}

main() {
  run_in_container "$@"
  mode="${1:---asan}"
  case "$mode" in
    --asan)
      run_sanitizer "ASan/LSan/UBSan" "/workspace/build/asan" "-fsanitize=address,undefined -fno-omit-frame-pointer -g"
      ;;
    --tsan)
      run_sanitizer "TSan" "/workspace/build/tsan" "-fsanitize=thread -g"
      ;;
    --flake)
      bdir="/workspace/build/tsan"
      if [ ! -d "$bdir" ]; then
        cmake -B "$bdir" -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_CXX_FLAGS="-fsanitize=thread -g" -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=thread -g"
      fi
      cmake --build "$bdir" -j"$(nproc)"
      SDL_AUDIODRIVER=dummy TSAN_OPTIONS="halt_on_error=1:suppressions=/workspace/tsan_suppressions.txt" \
        ctest --test-dir "$bdir" --repeat until-fail:3 --output-on-failure \
        -R "HotPathLockFreeTsanTest|PersistenceResilienceTest|StreamDropRecoveryTest|AppHostTest"
      ;;
    --all)
      run_sanitizer "ASan/LSan/UBSan" "/workspace/build/asan" "-fsanitize=address,undefined -fno-omit-frame-pointer -g"
      run_sanitizer "TSan" "/workspace/build/tsan" "-fsanitize=thread -g"
      ;;
    *)
      printf 'Usage: %s [--asan|--tsan|--flake|--all]\n' "$0" >&2
      exit 2
      ;;
  esac
}

main "$@"

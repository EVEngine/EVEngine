# Copy native shared libraries into the Gradle jniLibs tree.
# In Android test-app mode the runner lives in test/libmain.so (zeroerr suite);
# otherwise it is the engine's src/engine/libmain.so.
sync/android-libs:
	cmake -DBUILD_DIR="$(BUILD_DIR)" -DJNI_LIBS="$(JNI_LIBS)" -DANDROID_ABI="$(ANDROID_ABI)" -DANDROID_NDK="$(ANDROID_NDK)" -P cmake/sync_android_libs.cmake

ANDROID_TEST_STAGE = $(APK_DIR)/app/build/evengine-test
ANDROID_TEST_APK = $(APK_DIR)/app/build/outputs/apk/runner/app-runner.apk
ANDROID_TEST_ACTIVITY = com.evengine.example.testapp/com.evengine.example.EVTestActivity
.PHONY: install/android-test-debug

# Populate APK assets/game from a source tree (do not hand-edit assets/game).
#   make sync/android-assets                 # default: demo shell
#   make sync/android-assets ANDROID_GAME=example
sync/android-assets:
	@set -eu; \
	if [ "$(ANDROID_GAME)" = "example" ]; then \
	  src="example"; \
	elif [ "$(ANDROID_GAME)" = "demo" ]; then \
	  src="platform/android/game-shell"; \
	elif [ -d "$(ANDROID_GAME)" ]; then \
	  src="$(ANDROID_GAME)"; \
	else \
	  echo "ANDROID_GAME must be 'demo', 'example', or a directory (got: $(ANDROID_GAME))"; \
	  exit 1; \
	fi; \
	src=$$(cd "$$src" && pwd -P); \
	parent=$$(cd "$$(dirname "$(ANDROID_ASSETS_GAME)")" && pwd -P); \
	target="$$parent/$$(basename "$(ANDROID_ASSETS_GAME)")"; \
	case "$$src/" in "$$target/"*) echo "Android game source overlaps its destination" >&2; exit 1;; esac; \
	case "$$target/" in "$$src/"*) echo "Android game destination overlaps its source" >&2; exit 1;; esac; \
	stage=$$(mktemp -d "$$parent/.android-game.XXXXXX"); \
	trap 'rm -rf "$$stage"' EXIT; \
	mkdir "$$stage/game"; \
	cp -R "$$src"/. "$$stage/game/"; \
	touch "$$stage/game/.gitkeep"; \
	if [ -e "$$target" ] || [ -L "$$target" ]; then mv "$$target" "$$stage/previous"; fi; \
	if ! mv "$$stage/game" "$$target"; then \
	  if [ -e "$$stage/previous" ] || [ -L "$$stage/previous" ]; then \
	    if ! mv "$$stage/previous" "$$target"; then \
	      trap - EXIT; echo "Previous Android game assets retained at $$stage/previous" >&2; \
	    fi; \
	  fi; \
	  exit 1; \
	fi; \
	echo "Synced Android game assets ($$src) -> $$target"

# Populate APK assets/test + assets/examples for the Android test app
# (EVTestActivity unpacks them to <files>/evengine_test at first launch).
sync/android-test-assets:
	cmake -E rm -rf "$(ANDROID_TEST_STAGE)/assets/test" "$(ANDROID_TEST_STAGE)/assets/examples"
	cmake -E copy_directory test "$(ANDROID_TEST_STAGE)/assets/test"
	cmake -E copy_directory examples "$(ANDROID_TEST_STAGE)/assets/examples"

install/android-debug:
	$(ANDROID_SDK)/platform-tools/adb install -r \
		$(APK_DIR)/app/build/outputs/apk/debug/app-debug.apk

run/android-debug: install/android-debug
	$(ANDROID_SDK)/platform-tools/adb shell am start -n com.evengine.example/.EVEngineActivity

log/android:
	$(ANDROID_SDK)/platform-tools/adb logcat -s EVEngineActivity:I SDL:V SDL/APP:V vulkan:V libc:F DEBUG:F

# ---- Android test app (zeroerr suite as libmain.so) ----
#   make build/android-debug-test        # configure + deps + engine/tests + APK
#   make run/android-test-debug [FILTER=math.*]   # install + launch on device
#   make log/android-test                # stream test results from logcat
build/android-debug-test: build/android-debug-test/build.ninja
	cmake --build $@ --target deps -j $(ANDROID_JOBS)
	cmake --build $@ -j $(ANDROID_JOBS)
	$(MAKE) sync/android-libs BUILD_DIR=build/android-debug-test JNI_LIBS="$(ANDROID_TEST_STAGE)/jniLibs/$(ANDROID_ABI)"
	$(MAKE) sync/android-test-assets
	cd "$(APK_DIR)" && JAVA_HOME="$(JAVA_HOME)" ANDROID_HOME="$(ANDROID_SDK)" ./gradlew assembleRunner -PevengineAbi="$(ANDROID_ABI)"

build/android-debug-test/build.ninja:
	cmake -G Ninja \
		-DCMAKE_TOOLCHAIN_FILE=$(ANDROID_NDK)/build/cmake/android.toolchain.cmake \
		-DANDROID_ABI=$(ANDROID_ABI) \
		-DANDROID_PLATFORM=$(ANDROID_PLATFORM) \
		-DANDROID_STL=$(ANDROID_STL) \
		-DCMAKE_BUILD_TYPE=Debug \
		-DBUILD_PLATFORM=android \
		-DBUILD_TESTING=ON \
		-DEVENGINE_ANDROID_TEST_APP=ON \
		-DEVENGINE_DOWNLOAD_CLASSIC_SCENES=OFF \
		-DEVENGINE_DOWNLOAD_SPINE_MODELS=OFF \
		-DEVENGINE_DOWNLOAD_SKINNED_CHARACTER=OFF \
		$(DEBUG_LEVEL_FLAG) \
		$(CMAKE_EXTRA_ARGS) \
		-B build/android-debug-test -S .

FILTER ?=
install/android-test-debug:
	"$(ANDROID_SDK)/platform-tools/adb" install -r "$(ANDROID_TEST_APK)"

run/android-test-debug: install/android-test-debug
	@if [ -n "$(FILTER)" ]; then \
	  "$(ANDROID_SDK)/platform-tools/adb" shell am start -n "$(ANDROID_TEST_ACTIVITY)" --es evengine.test.filter "$(FILTER)"; \
	else \
	  "$(ANDROID_SDK)/platform-tools/adb" shell am start -n "$(ANDROID_TEST_ACTIVITY)"; \
	fi

log/android-test:
	$(ANDROID_SDK)/platform-tools/adb logcat -c
	$(ANDROID_SDK)/platform-tools/adb logcat -s EVEngineTest:V SDL:V vulkan:V libc:F DEBUG:F


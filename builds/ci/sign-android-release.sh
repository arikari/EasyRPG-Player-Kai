#!/usr/bin/env bash
# Sign outside Gradle and outside the persistent build caches.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"

: "${ANDROID_SDK_ROOT:?Missing Android SDK}"

unsigned_apk="${1:?Missing unsigned APK path}"
signed_apk="${2:?Missing signed APK path}"
build_tools="$ANDROID_SDK_ROOT/build-tools/36.0.0"

badging="$("$build_tools/aapt2" dump badging "$unsigned_apk")"
if grep -q '^application-debuggable' <<< "$badging"; then
	echo "Refusing to sign a debuggable APK." >&2
	exit 1
fi

umask 077
signing_dir="$(mktemp -d)"
trap 'rm -rf -- "$signing_dir"' EXIT

keystore=""
store_password=""
key_alias=""
key_password=""

if [ -n "${ANDROID_RELEASE_KEYSTORE_BASE64:-}" ]; then
	: "${ANDROID_RELEASE_STORE_PASSWORD:?Missing release store password}"
	: "${ANDROID_RELEASE_KEY_ALIAS:?Missing release key alias}"
	: "${ANDROID_RELEASE_KEY_PASSWORD:?Missing release key password}"
	keystore="$signing_dir/release.jks"
	printf '%s' "$ANDROID_RELEASE_KEYSTORE_BASE64" | base64 --decode > "$keystore"
	store_password="$ANDROID_RELEASE_STORE_PASSWORD"
	key_alias="$ANDROID_RELEASE_KEY_ALIAS"
	key_password="$ANDROID_RELEASE_KEY_PASSWORD"
	unset ANDROID_RELEASE_KEYSTORE_BASE64 ANDROID_RELEASE_STORE_PASSWORD ANDROID_RELEASE_KEY_ALIAS ANDROID_RELEASE_KEY_PASSWORD
	echo "Signing $(basename "$signed_apk") with configured release keystore"
else
	keystore="${ANDROID_NIGHTLY_KEYSTORE_FILE:-$REPO_ROOT/builds/android/nightly-debug.keystore}"
	if [ ! -s "$keystore" ]; then
		echo "Missing nightly signing keystore: $keystore" >&2
		exit 1
	fi
	store_password="${ANDROID_NIGHTLY_STORE_PASSWORD:-easyrpgkai}"
	key_alias="${ANDROID_NIGHTLY_KEY_ALIAS:-easyrpg-kai-nightly}"
	key_password="${ANDROID_NIGHTLY_KEY_PASSWORD:-easyrpgkai}"
	echo "Signing $(basename "$signed_apk") with public nightly keystore"
fi

"$build_tools/zipalign" -c -P 16 4 "$unsigned_apk"
ANDROID_SIGN_STORE_PASSWORD="$store_password" ANDROID_SIGN_KEY_PASSWORD="$key_password" \
	"$build_tools/apksigner" sign \
	--ks "$keystore" \
	--ks-key-alias "$key_alias" \
	--ks-pass env:ANDROID_SIGN_STORE_PASSWORD \
	--key-pass env:ANDROID_SIGN_KEY_PASSWORD \
	--out "$signing_dir/signed.apk" \
	"$unsigned_apk"
"$build_tools/apksigner" verify --verbose --print-certs "$signing_dir/signed.apk"
cp "$signing_dir/signed.apk" "$signed_apk"

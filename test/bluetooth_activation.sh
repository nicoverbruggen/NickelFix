#!/bin/sh
set -eu

# Give this bus only the two test services. Never load the host's service files.
dir=$(mktemp -d /tmp/nickelfix-dbus.XXXXXXXX)
trap 'rm -rf "$dir"' EXIT
ln -s "$1" "$dir/adapter"
export DBUS_SYSTEM_BUS_ADDRESS="unix:path=$dir/bus"
cat > "$dir/bus.conf" <<EOF
<busconfig>
  <type>session</type>
  <listen>$DBUS_SYSTEM_BUS_ADDRESS</listen>
  <servicedir>$dir</servicedir>
  <policy context="default">
    <allow user="*"/>
    <allow own="*"/>
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
  </policy>
</busconfig>
EOF
for service in com.kobo.mtk.bluedroid org.bluez; do
    cat > "$dir/$service.service" <<EOF
[D-BUS Service]
Name=$service
Exec=$dir/adapter --serve $service
EOF
done

# The macOS Qt SDK loads libdbus at runtime.
if [ "$(uname -s)" = Darwin ]; then
    export DYLD_FALLBACK_LIBRARY_PATH="$(dirname "$(command -v dbus-daemon)")/../lib${DYLD_FALLBACK_LIBRARY_PATH:+:$DYLD_FALLBACK_LIBRARY_PATH}"
fi
dbus-run-session --config-file="$dir/bus.conf" -- "$1" --check

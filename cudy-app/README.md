# Cudy Signal

Standalone Qt Quick application for Cudy router cellular status. It displays
the LTE band frequency, RSRP, SINR, signal bars, network and public IP, with a
rolling signal history graph. The RSRP and SINR graph colors can be edited in
Settings.

## Build and run

Requires Qt 6.5 or newer with Core, Gui, Qml, Quick, Quick Controls 2, and
Network development components, plus CMake 3.21 or newer and a C++17 compiler.
`avahi-browse` from `avahi-utils` is optional when the router login salt is
entered manually.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/cudy-signal
```

Configure the router URL, password, optional login salt, cellular interface,
and polling interval from the gear button. Settings are saved with `QSettings`.

The app currently accepts the router's self-signed TLS certificate to match
the existing widget's local-router behavior. Use it only on a trusted local
network. The password is stored by `QSettings` in the user's configuration
file; OS keyring integration is a possible follow-up.

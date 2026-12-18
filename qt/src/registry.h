// Self-registration of QML types and singletons, so a new C++ object needs no
// edit to main.cpp: in its .cpp file,
//
//   SONIX_QML_REGISTER(wifi, [] {
//       qmlRegisterSingletonInstance("Sonix.Backend", 1, 0, "Wifi", Wifi::instance());
//   })
//
// The functions run in main() after the application and the backend are up
// (config, language, storage, library, Bluetooth, Wi-Fi), just before the QML
// is loaded -- not at static initialisation.
#pragma once

#include <functional>

namespace sonix {
struct QmlRegistration {
	QmlRegistration(const char *name, std::function<void()> fn);
};
void run_qml_registrations();
}

#define SONIX_QML_REGISTER(name, fn) \
	static const sonix::QmlRegistration sonix_qml_registration_##name(#name, fn);

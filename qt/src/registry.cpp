#include "registry.h"

#include <cstdio>
#include <vector>

namespace {
struct Entry {
	const char *name;
	std::function<void()> fn;
};
// A function-local static: the registrations run during static
// initialisation, in no set order across files.
std::vector<Entry> &entries()
{
	static std::vector<Entry> list;
	return list;
}
}

sonix::QmlRegistration::QmlRegistration(const char *name, std::function<void()> fn)
{
	entries().push_back({name, std::move(fn)});
}

void sonix::run_qml_registrations()
{
	for (auto &e : entries())
		e.fn();
}

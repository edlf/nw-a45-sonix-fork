#include "translator.h"

extern "C" {
#include "src/system/core/lang.h"
}

Translator *Translator::instance()
{
	static Translator *t = new Translator;
	return t;
}

QString Translator::t(const QString &key) const
{
	return QString::fromUtf8(::tr(key.toUtf8().constData()));
}

void Translator::languageChanged()
{
	m_rev++;
	emit revChanged();
}

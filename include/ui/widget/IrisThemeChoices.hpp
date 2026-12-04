#pragma once
#include <QComboBox>
#include <QCoreApplication>

namespace IrisThemeChoices {
// Both Appearance and Basic Settings edit exactly the same IDs.
inline void populate(QComboBox *picker) {
    picker->clear();
    picker->addItem(QStringLiteral("Linear"), QStringLiteral("IrisLinear"));
    picker->addItem(QCoreApplication::translate("DialogBasicSettings", "Light"), QStringLiteral("IrisLight"));
    picker->addItem(QCoreApplication::translate("DialogBasicSettings", "Dark"), QStringLiteral("IrisDark"));
    picker->addItem(QStringLiteral("AMOLED"), QStringLiteral("IrisAmoled"));
}
}

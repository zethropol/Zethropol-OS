#include "TeknoHaberPlugin.h"
#include "NewsModel.h"

#include <QQmlEngine>

void TeknoHaberPlugin::registerTypes(const char *uri) {
    qmlRegisterType<zethropol::teknohaber::NewsModel>(uri, 1, 0, "NewsModel");
}

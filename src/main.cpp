#include "SwiftViewer.h"
#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QImageReader>
#include <QThreadPool>

int main(int argc, char* argv[]) {
    qputenv("QT_MEDIA_BACKEND", "windows");
    QImageReader::setAllocationLimit(512);

    QApplication app(argc, argv);
    QThreadPool::globalInstance()->setMaxThreadCount(8);
    QDir::setCurrent(QCoreApplication::applicationDirPath());
    app.setApplicationName("SwiftView");
    app.setWindowIcon(QIcon(":/icon.ico"));

    const QStringList args = QCoreApplication::arguments();
    SwiftViewer viewer((args.size() > 1) ? args.at(1) : QString());
    viewer.show();
    return app.exec();
}

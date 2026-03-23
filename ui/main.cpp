#include "UiPreviewWindow.h"

#include <QApplication>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    UiPreviewWindow window;
    window.show();
    return app.exec();
}

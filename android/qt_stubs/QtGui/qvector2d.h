// Android build only. The Qt that CI builds against (OCPNAndroidCommon) has
// a forwarding QtGui/qvector2d.h but not the math3d source it points to, so
// including <QtGui/QInputMethodEvent> (qevent.h) failed (runs 48209505901,
// 48209824858). qevent.h holds a QVector2D as a private field of QMouseEvent
// and only declares functions with it, so it needs the type's size and
// layout, nothing else. This class has Qt 5's layout (two floats, trivially
// copyable); the plugin never uses QVector2D itself. This directory is
// searched before Qt's own include directory.
#ifndef LOP_QVECTOR2D_STUB_H
#define LOP_QVECTOR2D_STUB_H

#include <QtCore/qglobal.h>

QT_BEGIN_NAMESPACE
class QVector2D {
private:
    float v[2];
};
QT_END_NAMESPACE

#endif

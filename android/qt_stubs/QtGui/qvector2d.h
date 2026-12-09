// Android build only. The Qt that CI builds against (OCPNAndroidCommon) has
// a forwarding QtGui/qvector2d.h but not the math3d source it points to, so
// including <QtGui/QInputMethodEvent> (qevent.h) failed (run 48209505901).
// qevent.h only names QVector2D in function declarations: a declaration is
// enough. This directory is searched before Qt's own include directory.
#ifndef LOP_QVECTOR2D_STUB_H
#define LOP_QVECTOR2D_STUB_H

#include <QtCore/qglobal.h>

QT_BEGIN_NAMESPACE
class QVector2D;
QT_END_NAMESPACE

#endif

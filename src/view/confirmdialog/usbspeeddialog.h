#ifndef USBSPEEDDIALOG_H
#define USBSPEEDDIALOG_H

#include "messagedialog.h"

#include <QObject>

/*
 * Shown before connecting a device that is connected below USB 3 SuperSpeed.
 * Accepted: connect anyway. Rejected: cancel the connection.
 */
class UsbSpeedDialog : public MessageDialog {
    Q_OBJECT

public:
    UsbSpeedDialog(QString details, QWidget* parent = nullptr);

protected slots:
    virtual void onAccepted();
};

#endif // USBSPEEDDIALOG_H

#ifndef DEVICECONNECTOR_H
#define DEVICECONNECTOR_H

#include <QThread>

#include "messagedispatcher.h"

class DeviceConnector : public QThread {
    Q_OBJECT

public:
    DeviceConnector();
    ~DeviceConnector();

    void setDeviceId(QString deviceId);
    void setCheckUsbSpeed(bool flag);
    MessageDispatcher * getMessageDispatcher();
    void destroyMessageDispatcher();

protected:
    void run() override;

private:
    QString deviceId;
    MessageDispatcher * msgDisp = nullptr;
    bool checkUsbSpeed = true; /*!< Check the USB speed before connecting (false when the user chose to connect anyway) */

signals:
    void deviceConnected(ErrorCodes_t ret);
    void usbSpeedTooLow(QString details); 
};

#endif // DEVICECONNECTOR_H

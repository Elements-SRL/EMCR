#include "deviceconnector.h"

using namespace e384CommLib;

DeviceConnector::DeviceConnector() :
    QThread() {

}

DeviceConnector::~DeviceConnector() {
    this->destroyMessageDispatcher();
}

void DeviceConnector::setDeviceId(QString deviceId) {
    this->deviceId = deviceId;
}

void DeviceConnector::setCheckUsbSpeed(bool flag) {
    this->checkUsbSpeed = flag;
}

MessageDispatcher * DeviceConnector::getMessageDispatcher() {
    return msgDisp;
}

void DeviceConnector::destroyMessageDispatcher() {
    if (msgDisp != nullptr) {
        delete msgDisp;
        msgDisp = nullptr;
    }
}

void DeviceConnector::run() {
    /*! Opal Kelly devices need USB 3 SuperSpeed to acquire data reliably: if the device is connected
     *  at a lower speed, stop here and let the user choose (MainController::onUsbSpeedTooLow).
     *  Other results (devices without the check, speed not available...) do not stop the connection. */
    if (checkUsbSpeed) {
        UsbSpeed_t speed;
        std::string details;
        if (MessageDispatcher::getUsbSpeedStatus(deviceId.toStdString(), speed, details) == ErrorNotConnectedToUsb3) {
            msgDisp = nullptr;
            emit usbSpeedTooLow(QString::fromStdString(details));
            return;
        }
    }

    ErrorCodes_t ret = MessageDispatcher::connectDevice(deviceId.toStdString(), msgDisp);
    if (ret != Success) {
        msgDisp = nullptr;
    }
    emit deviceConnected(ret);
}


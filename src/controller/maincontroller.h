#ifndef MAINCONTROLLER_H
#define MAINCONTROLLER_H

#include <optional>

#include <QObject>
#include <QThread>

#include "mainwindow.h"
#include "devicedetector.h"
#include "deviceconnector.h"
#include "upgradefwcontroller.h"
#include "bigplotcontroller.h"
#include "chessboardcontroller.h"
#include "singlechannelcontroller.h"
#include "multiplechannelcontroller.h"
#include "boardcontroller.h"
#include "devicecontroller.h"
#include "measurementoverviewcontroller.h"
#include "devicedataproducer.h"
#include "controllerwithconsumer.h"
#include "livestatisticsconsumer.h"
#include "protocolmanager.h"
#include "statearraycontroller.h"
#include "compensationcontroller.h"
#include "plotpreferencescontroller.h"
#include "autodecloggercontroller.h"
#include "temperaturecontroller.h"
#include "debugcontroller.h"
#include "plotdetailcontroller.h"
#include "splashscreen/splashview.h"

class MainController : public QObject {
    Q_OBJECT

public:
    MainController();
    ~MainController();

    void setMainWindow(MainWindow * mainWindow);
    void setSplash(SplashView *s);

public slots:
    void onDevicesListChanged(std::vector <std::string> devicesList);
    void onConnect(bool flag);
    void onDisconnect();
    void onUpgradeFw();
    void onResetHw();
    void onDeviceConnected(ErrorCodes_t ret);
    void onUsbSpeedTooLow(QString details);
    void onFtdiDriverError(QString details);
    void onCyUsbDriverError(QString details);
    void onOkDriverError(QString details);
    void onMainWindowCreated();
    void onVcCurrentRangeSelected();
    void onVcVoltageRangeSelected();
    void onCcCurrentRangeSelected();
    void onCcVoltageRangeSelected();
    void onVcVoltageFilterSelected(int idx);
    void onCcCurrentFilterSelected(int idx);
    void onSamplingRateSelected(int idx);
    void onDownsamplingRatioSelected(int idx);
    void onClampingModalitySelected(ClampingModality_t mode);
    void onThemeUpdated();
    void notifyCalibrationStatus();

private:
    void startProducer();
    void stopAndDestroyProducerConsumers();
    void destroyControllers();
    void checkReadyToSwitchFromSplash();

    MessageDispatcher * msgDisp = nullptr;
    ApplicationStatus * appStatus = nullptr;
    MainWindow * mainWindow = nullptr;
    SplashView *splash = nullptr;
    bool introMinDurationPassed = false;
    bool firstDeviceScanDone = false;

    /*! Connection state: device lists delivered while connecting/connected must not touch the selection */
    bool connecting = false;
    QString connectingSerial;
    QString usbSpeedWarning; /*!< Set when the user connects anyway below USB 3: notified once connected */
    std::vector <std::string> lastDevicesList;

    DeviceDetector * deviceDetector = nullptr;
    QThread deviceDetectorThread;

    DeviceConnector * deviceConnector = nullptr;

    UpgradeFwController * upgradeFwController = nullptr;

    DeviceDataProducer * deviceDataProducer = nullptr;
    LiveStatisticsConsumer * liveStatisticsConsumer = nullptr;

    std::vector <ControllerWithConsumer *> controllersWithConsumer;

    BigPlotController * bigPlotController = nullptr;
    ChessboardController * chessboardController = nullptr;
    SingleChannelController * singleChannelController = nullptr;
    MultipleChannelController * multipleChannelController = nullptr;
    BoardController * boardController = nullptr;
    DeviceController * deviceController = nullptr;
    StateArrayController * stateArrayController = nullptr;
    TemperatureController * temperatureController = nullptr;
    DebugController * debugController = nullptr;
    CompensationController * compensationController = nullptr;
    MeasurementOverviewController * measurementOverviewController = nullptr;
    PlotPreferencesController * plotPreferencesController = nullptr;
    AutoDecloggerController* autoDecloggerController = nullptr;
    PlotDetailController* plotDetailController = nullptr;

    ProtocolManager * voltageProtocolManager = nullptr;
    ProtocolManager * currentProtocolManager = nullptr;

    int voltageChannelsNumber;
    int currentChannelsNumber;
    int boardsNumber;

    std::optional <std::vector <RangedMeasurement>> previousVoltageRange = std::nullopt;
    std::optional <std::vector <RangedMeasurement>> previousCurrentRange = std::nullopt;

signals:
    void startDetecting();
    void stopDetecting();
    void devicesListChanged(std::vector <std::string> devicesList);
    void connectDevice(bool flag, ErrorCodes_t err);
};

#endif // MAINCONTROLLER_H

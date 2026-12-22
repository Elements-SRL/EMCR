#include "maincontroller.h"
#include "statearraycontroller.h"
#include "mainwindow.h"
#include "application_status.h"
#include "errormanager.h"
#include "globaldefines.h"
#include "confirmdialog/confirmationdialog.h"
#include "confirmdialog/usbspeeddialog.h"
#include "themecontroller.h"
#include "notificationcenter.h"
#include <qwt_plot.h>
#include <qwt_plot_canvas.h>

MainController::MainController() {
    /*! Set up device detector */
    deviceDetector = new DeviceDetector;
    deviceDetector->moveToThread(&deviceDetectorThread);

    connect(this, &MainController::startDetecting, deviceDetector, &DeviceDetector::onStartDetecting);
    connect(this, &MainController::stopDetecting, deviceDetector, &DeviceDetector::onStopDetecting);

    deviceDetectorThread.start();

    /*! Set up device connector */
    deviceConnector = new DeviceConnector;

    connect(deviceConnector, &DeviceConnector::deviceConnected, this, &MainController::onDeviceConnected);
    connect(deviceConnector, &DeviceConnector::usbSpeedTooLow, this, &MainController::onUsbSpeedTooLow);

    upgradeFwController = new UpgradeFwController;

    setMainWindow(new MainWindow());
}

MainController::~MainController() {
    deviceDetectorThread.quit();
    deviceDetectorThread.wait();

    this->onConnect(false);

    delete mainWindow;

    if (deviceDetector != nullptr) {
        delete deviceDetector;
        deviceDetector = nullptr;
    }

    if (deviceConnector != nullptr) {
        delete deviceConnector;
        deviceConnector = nullptr;
        /*! The messageDispatcher is destroyed by the deviceConnector */
        msgDisp = nullptr;
    }

    if (upgradeFwController != nullptr) {
        delete upgradeFwController;
        upgradeFwController = nullptr;
    }
}

void MainController::setMainWindow(MainWindow * mainWindow) {
    this->mainWindow = mainWindow;

    connect(deviceDetector, &DeviceDetector::devicesListChanged, this, &MainController::onDevicesListChanged);
    connect(deviceDetector, &DeviceDetector::ftdiDriverError, this, &MainController::onFtdiDriverError);
    connect(deviceDetector, &DeviceDetector::cyUsbDriverError, this, &MainController::onCyUsbDriverError);
    connect(deviceDetector, &DeviceDetector::okDriverError, this, &MainController::onOkDriverError);
    connect(mainWindow->getConnectButton(), &QPushButton::clicked, this, &MainController::onConnect);
    connect(mainWindow, &MainWindow::confirmDisconnectDevice, this, &MainController::onDisconnect);
    connect(mainWindow, &MainWindow::sigUpgradeFw, this, &MainController::onUpgradeFw);
    connect(mainWindow, &MainWindow::sigResetHw, this, &MainController::onResetHw);

    if (this->splash != nullptr) {
        this->splash->show();
    }

    introMinDurationPassed = false;

    QTimer::singleShot(2000, this, [this]() {
        introMinDurationPassed = true;
        checkReadyToSwitchFromSplash();
    });

    emit startDetecting();
}

void MainController::setSplash(SplashView *s){
    this->splash = s;
    splash->show();
}

void MainController::onDevicesListChanged(std::vector <std::string> devicesList) {
    lastDevicesList = devicesList;

    /*! stopDetecting is a queued signal: the detector can still deliver a scan made while
     *  the device was being opened (the list may then lack the device or be reordered).
     *  While connecting/connected the combo box must keep the selected device:
     *  the last list is applied when the device is disconnected */
    if (connecting || msgDisp != nullptr) {
        return;
    }

    this->mainWindow->setDevicesList(devicesList);

    // At least one scan done
    firstDeviceScanDone = true;

    checkReadyToSwitchFromSplash();
}

void MainController::onConnect(bool flag) {
    emit stopDetecting();
    QString serial = mainWindow->getSelectedSerialNumber();

    if (flag) {
        connecting = true;
        connectingSerial = serial;
        mainWindow->setConnecting(true);  /* Locks button and combo box until onDeviceConnected */
        usbSpeedWarning.clear();
        deviceConnector->setDeviceId(serial);
        deviceConnector->setCheckUsbSpeed(true);
        deviceConnector->start();
    }
    else {
        previousVoltageRange.reset();
        previousCurrentRange.reset();

        mainWindow->connectDevice(false, Success);
        this->stopAndDestroyProducerConsumers();

        if (appStatus != nullptr) {
            delete appStatus;
            appStatus = nullptr;
        }

        if (msgDisp != nullptr) {
            msgDisp->disconnectDevice();
            deviceConnector->destroyMessageDispatcher();
            msgDisp = nullptr;
            mainWindow->setMessageDispatcher(msgDisp);
        }

        connecting = false;
        // Lists received while connected were not applied
        mainWindow->setDevicesList(lastDevicesList);

        emit startDetecting();
    }
}

void MainController::onDisconnect() {
    previousVoltageRange.reset();
    previousCurrentRange.reset();

    mainWindow->connectDevice(false, Success);
    this->stopAndDestroyProducerConsumers();

    if (appStatus != nullptr) {
        delete appStatus;
        appStatus = nullptr;
    }

    if (msgDisp != nullptr) {
        msgDisp->disconnectDevice();
        deviceConnector->destroyMessageDispatcher();
        msgDisp = nullptr;
        mainWindow->setMessageDispatcher(msgDisp);
    }

    connecting = false;
    // Lists received while connected were not applied
    mainWindow->setDevicesList(lastDevicesList);

    emit startDetecting();

    // Centering the main window
    QCoreApplication::processEvents();
    mainWindow->adjustSize();
    auto screenGeometry = mainWindow->screen()->geometry();
    mainWindow->move(screenGeometry.center() - mainWindow->rect().center());
}


void MainController::onUpgradeFw() {
    upgradeFwController->openView(mainWindow->getSelectedSerialNumber());
}

void MainController::onResetHw() {
    msgDisp->resetAsic(true);
    QThread::msleep(10);
    msgDisp->resetAsic(false);
}

/*
 * The device is connected below USB 3 SuperSpeed: the connector stopped before connecting.
 * The user chooses whether to connect anyway (the warning is then repeated in the notification center)
 * or to cancel the connection.
 */
void MainController::onUsbSpeedTooLow(QString details) {
    UsbSpeedDialog dialog(details, mainWindow);
    if (dialog.exec() == QDialog::Accepted) {
        usbSpeedWarning = details;
        deviceConnector->wait();  /* run() already returned: wait until the thread has finished, then restart it */
        deviceConnector->setCheckUsbSpeed(false);
        deviceConnector->start();
        return;
    }

    connecting = false;
    mainWindow->setConnecting(false);
    // Lists received while connecting were not applied
    mainWindow->setDevicesList(lastDevicesList);

    emit startDetecting();
}

void MainController::onDeviceConnected(ErrorCodes_t ret) {
    bool connectionSuccessful = (ret == Success);
    connecting = false;

    if (connectionSuccessful) {
        msgDisp = deviceConnector->getMessageDispatcher();
        mainWindow->setMessageDispatcher(msgDisp);

        std::string sn;
        msgDisp->getSerialNumber(sn);
        QString connectedSerial = sn.empty() ? connectingSerial : QString::fromStdString(sn);
        mainWindow->setConnectedSerial(connectedSerial);

        mainWindow->showHideConnectedDevice(true);
        notifyCalibrationStatus();  /* Notifies calibration errors/status to user */
        if (!usbSpeedWarning.isEmpty()) {
            /*! The user chose to connect below USB 3 SuperSpeed */
            NotificationCenter::getInstance().addNotification(usbSpeedWarning, NOTIFY_ERROR);
            usbSpeedWarning.clear();
        }

        msgDisp->getChannelNumberFeatures(voltageChannelsNumber, currentChannelsNumber);
        msgDisp->getBoardsNumberFeatures(boardsNumber);

        mainWindow->connectDevice(true, ret);
        this->onMainWindowCreated();
        mainWindow->restoreUISettings();

        // Centering the main window
        QCoreApplication::processEvents();
        mainWindow->adjustSize();
        auto screenGeometry = mainWindow->screen()->geometry();
        mainWindow->move(screenGeometry.center() - mainWindow->rect().center());

    } else {
        usbSpeedWarning.clear();
        mainWindow->connectDevice(false, ret);
        mainWindow->showHideConnectedDevice(false);

        QString message = "Connection failed. Check device connection.";
        if (ret == ErrorFtdiDriverNotFound || ret == ErrorCyUsbDriverNotFound || ret == ErrorOkDriverNotFound) {
            /*! A library is missing: checking the connection would not help */
            message = "Connection failed. " + commLibCode2error(ret) + ".";
        }
        NotificationCenter::getInstance().addNotification(message, NOTIFY_ERROR);

        emit startDetecting();
    }
}

void MainController::onMainWindowCreated() {
    /*********\
     * Model *
    \*********/

    appStatus = new ApplicationStatus(msgDisp);
    appStatus->setChannelSelected(0, true);

    /************\
     * Producer *
    \************/

    deviceDataProducer = new DeviceDataProducer(appStatus);

    /*! Plots durations */
    Measurement_t defaultPlotDuration = {2.0, UnitPfxNone, "s"};
    deviceController = new DeviceController(appStatus, mainWindow);
    bigPlotController = new BigPlotController(appStatus, deviceDataProducer, defaultPlotDuration, mainWindow, deviceController);
    chessboardController = new ChessboardController(appStatus, deviceDataProducer, defaultPlotDuration, mainWindow);
    controllersWithConsumer.push_back(chessboardController);
//    COMPENSATION CONTROLLER MUST BE INITIALIZED BEFORE CONTROLLER CHANNEL
    compensationController = new CompensationController(msgDisp, mainWindow);
    multipleChannelController = new MultipleChannelController(appStatus, mainWindow);
    singleChannelController = new SingleChannelController(appStatus, mainWindow);
    boardController = new BoardController(msgDisp, mainWindow);
    measurementOverviewController = new MeasurementOverviewController(appStatus, deviceDataProducer, mainWindow);
    controllersWithConsumer.push_back(measurementOverviewController);
    plotPreferencesController = new PlotPreferencesController(msgDisp, mainWindow);
    if (msgDisp->hasProtocols() == Success) {
        voltageProtocolManager = new ProtocolManager(msgDisp);
        currentProtocolManager = new ProtocolManager(msgDisp);
    }

    autoDecloggerController = new AutoDecloggerController(appStatus, mainWindow, deviceDataProducer);
    controllersWithConsumer.push_back(autoDecloggerController);

    std::vector <std::string> temperatureNames;
    std::vector <e384cl::RangedMeasurement_t> temperatureRanges;
    if (appStatus->getTemperatureChannelsNum() > 0) {
        temperatureController = new TemperatureController(appStatus, mainWindow);
    }

    if (debugControlsEnabled()) {
        debugController = new DebugController(appStatus, mainWindow);
    }

    stateArrayController = new StateArrayController(msgDisp, mainWindow);

    plotDetailController = new PlotDetailController(appStatus, defaultPlotDuration, mainWindow, multipleChannelController, chessboardController, deviceDataProducer);
    /***************\
     * Controllers *
    \***************/

    for (auto &c: bigPlotController->getControllers()) {
        controllersWithConsumer.push_back(c);
    }
    controllersWithConsumer.push_back(plotDetailController);
    mainWindow->addViewActions();

    /***********\
     * Connect *
    \***********/

    if (debugController != nullptr) {
        connect(deviceDataProducer, &DeviceDataProducer::sigDebugData, debugController, &DebugController::sigWriteDebugData);
    }

    chessboardController->connectSingleChannelController(singleChannelController);
    chessboardController->connectMultipleChannelController(multipleChannelController);
    chessboardController->connectMeasurementOverviewController(measurementOverviewController);

    connect(deviceController, &DeviceController::sigVcCurrentRangeSelected,     this, &MainController::onVcCurrentRangeSelected);
    connect(deviceController, &DeviceController::sigVcVoltageRangeSelected,     this, &MainController::onVcVoltageRangeSelected);
    connect(deviceController, &DeviceController::sigCcCurrentRangeSelected,     this, &MainController::onCcCurrentRangeSelected);
    connect(deviceController, &DeviceController::sigCcVoltageRangeSelected,     this, &MainController::onCcVoltageRangeSelected);
    connect(deviceController, &DeviceController::sigVcVoltageFilterSelected,    this, &MainController::onVcVoltageFilterSelected);
    connect(deviceController, &DeviceController::sigCcCurrentFilterSelected,    this, &MainController::onCcCurrentFilterSelected);
    connect(deviceController, &DeviceController::sigSamplingRateSelected,       this, &MainController::onSamplingRateSelected);
    connect(deviceController, &DeviceController::sigDownsamplingRatioSelected,  this, &MainController::onDownsamplingRatioSelected);
    connect(deviceController, &DeviceController::sigClampingModalitySelected,   this, &MainController::onClampingModalitySelected);

    multipleChannelController->connectChessboardController(chessboardController);
    multipleChannelController->connectSingleChannelController(singleChannelController);
    multipleChannelController->connectBigPlotController(bigPlotController);
    multipleChannelController->connectPlotDetailController(plotDetailController);
    multipleChannelController->connectMeasurementOverviewController(measurementOverviewController);

    plotPreferencesController->connectBigPlotController(bigPlotController);
    plotPreferencesController->connectPlotDetailController(plotDetailController);
    plotPreferencesController->connectChessboardController(chessboardController);

    // Connecting Theme controller to plots
    connect(&ThemeController::getInstance(), &ThemeController::sigThemeUpdated, this, &MainController::onThemeUpdated);

    if (msgDisp->hasProtocols() == Success) {
        auto protocolDw = static_cast <ProtocolDockWidget *> (mainWindow->getDockWidget(MainWindow::DWProtocol));
        connect(voltageProtocolManager, &ProtocolManager::protocolRequestOutcome,   protocolDw->getVoltageProtocolList(), &ProtocolList::onProtocolRequestOutcome);
        connect(voltageProtocolManager, &ProtocolManager::currentApplied,           protocolDw->getVoltageProtocolList(), &ProtocolList::currentApplied);

        connect(currentProtocolManager, &ProtocolManager::protocolRequestOutcome,   protocolDw->getCurrentProtocolList(), &ProtocolList::onProtocolRequestOutcome);
        connect(currentProtocolManager, &ProtocolManager::currentApplied,           protocolDw->getCurrentProtocolList(), &ProtocolList::currentApplied);

        connect(voltageProtocolManager, &ProtocolManager::protocolStarted, bigPlotController, &BigPlotController::onProtocolStarted);
        connect(currentProtocolManager, &ProtocolManager::protocolStarted, bigPlotController, &BigPlotController::onProtocolStarted);

        connect(voltageProtocolManager, &ProtocolManager::protocolStarted, measurementOverviewController, &MeasurementOverviewController::onProtocolStarted);
        connect(currentProtocolManager, &ProtocolManager::protocolStarted, measurementOverviewController, &MeasurementOverviewController::onProtocolStarted);

        for (auto controller : bigPlotController->getControllers()) {
            connect(voltageProtocolManager, &ProtocolManager::protocolStarted, controller, &CentralWidgetController::onProtocolStarted);
            connect(currentProtocolManager, &ProtocolManager::protocolStarted, controller, &CentralWidgetController::onProtocolStarted);
        }

        connect(protocolDw, &ProtocolDockWidget::startProtocol,    this, [=] () {
            protocolDw->getVoltageProtocolList()->onStartProtocol();
            protocolDw->getAnalysisVoltageProtocolList()->onStartProtocol();
            protocolDw->getCurrentProtocolList()->onStartProtocol();
            protocolDw->getAnalysisCurrentProtocolList()->onStartProtocol();
            deviceController->handleProtocolStatusChanged(true);
        });
        connect(protocolDw, &ProtocolDockWidget::restartProtocol,    this, [=] () {
            voltageProtocolManager->onRestartProtocolRequest();
            currentProtocolManager->onRestartProtocolRequest();
        });
        connect(protocolDw, &ProtocolDockWidget::stopProtocol,     this, [=] () {
            protocolDw->getVoltageProtocolList()->onStopProtocol();
            protocolDw->getCurrentProtocolList()->onStopProtocol();
            deviceController->handleProtocolStatusChanged(false);
        });
        connect(protocolDw, &ProtocolDockWidget::sigRecordRequest, bigPlotController, &BigPlotController::onRecordRequest);
        connect(protocolDw->getVoltageProtocolList(), &ProtocolList::startProtocolRequest, voltageProtocolManager, &ProtocolManager::onStartProtocolRequest);
        connect(protocolDw->getVoltageProtocolList(), &ProtocolList::increaseProtocolId,   currentProtocolManager, &ProtocolManager::onIncreaseProtocolId);
        connect(protocolDw->getAnalysisVoltageProtocolList(), &ProtocolList::startProtocolRequest, voltageProtocolManager, &ProtocolManager::onStartProtocolRequest);
        connect(protocolDw->getAnalysisVoltageProtocolList(), &ProtocolList::increaseProtocolId,   currentProtocolManager, &ProtocolManager::onIncreaseProtocolId);
        connect(protocolDw->getCurrentProtocolList(), &ProtocolList::startProtocolRequest, currentProtocolManager, &ProtocolManager::onStartProtocolRequest);
        connect(protocolDw->getCurrentProtocolList(), &ProtocolList::increaseProtocolId,   voltageProtocolManager, &ProtocolManager::onIncreaseProtocolId);
        connect(protocolDw->getAnalysisCurrentProtocolList(), &ProtocolList::startProtocolRequest, currentProtocolManager, &ProtocolManager::onStartProtocolRequest);
        connect(protocolDw->getAnalysisCurrentProtocolList(), &ProtocolList::increaseProtocolId,   voltageProtocolManager, &ProtocolManager::onIncreaseProtocolId);
    }
    connect(mainWindow, &MainWindow::sigBoardMappingFileChoosen, this, [=](QString filepath) {
        appStatus->loadChannelMappingFromYaml(filepath.toStdString());
        chessboardController->onBoardMappingLoaded();
        singleChannelController->onBoardMappingLoaded();
        measurementOverviewController->boardMappingsLoaded();
    });

    if (temperatureController != nullptr) {
        connect(deviceDataProducer, &DeviceDataProducer::sigTemperatureRead, temperatureController, &TemperatureController::onTemperatureRead);
    }
    connect(deviceDataProducer, &DeviceDataProducer::bitRateComputed, mainWindow, &MainWindow::onBitRateComputed);
    connect(deviceDataProducer, &DeviceDataProducer::sigOnTimeRead, mainWindow, &MainWindow::onOnTimeRead);
    connect(deviceDataProducer, &DeviceDataProducer::sigSyncFaults, chessboardController, &ChessboardController::onSyncFaults);

    chessboardController->onDurationUpdated(defaultPlotDuration);
    RangedMeasurement plotRange = {0, defaultPlotDuration.value, 1, defaultPlotDuration.prefix, defaultPlotDuration.unit};
    bigPlotController->onRangeUpdated(plotRange);

    /*! Forced initialization at start */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->forceEmit();

    /*! \todo FCON questo potrebbe essere parametrizzato */

    std::vector<uint16_t> channelIndexes(currentChannelsNumber);
    for(int i = 0; i < currentChannelsNumber; i++){
        channelIndexes[i] = i;
    }

    plotPreferencesController->initializePlotColors();

    /*! Start threads */
    this->startProducer();

    multipleChannelController->onChannelsSelected();

    //for devices with less then 16 channels the traces are expanded by default
    multipleChannelController->addRemoveFromBigPlot(true);
}

void MainController::destroyControllers() {
    if (singleChannelController != nullptr) {
        delete singleChannelController;
        singleChannelController = nullptr;
    }

    if (multipleChannelController != nullptr) {
        delete multipleChannelController;
        multipleChannelController = nullptr;
    }

    if (chessboardController != nullptr) {
        delete chessboardController;
        chessboardController = nullptr;
    }

    if (compensationController != nullptr) {
        delete compensationController;
        compensationController = nullptr;
    }

    if (measurementOverviewController != nullptr) {
        delete measurementOverviewController;
        measurementOverviewController = nullptr;
    }

    if (plotPreferencesController != nullptr) {
        delete plotPreferencesController;
        plotPreferencesController = nullptr;
    }

    if (stateArrayController != nullptr) {
        delete stateArrayController;
        stateArrayController = nullptr;
    }

    if (boardController != nullptr) {
        delete boardController;
        boardController = nullptr;
    }

    if (deviceController != nullptr) {
        delete deviceController;
        deviceController = nullptr;
    }

    if (voltageProtocolManager != nullptr) {
        delete voltageProtocolManager;
        voltageProtocolManager = nullptr;
    }

    if (currentProtocolManager != nullptr) {
        delete currentProtocolManager;
        currentProtocolManager = nullptr;
    }

    if (bigPlotController != nullptr) {
        delete bigPlotController;
        bigPlotController = nullptr;
    }

    if (autoDecloggerController != nullptr) {
        delete autoDecloggerController;
        autoDecloggerController = nullptr;
    }

    if (debugController != nullptr) {
        delete debugController;
        debugController = nullptr;
    }

    if (temperatureController != nullptr) {
        delete temperatureController;
        temperatureController = nullptr;
    }

    if (plotDetailController != nullptr) {
        delete plotDetailController;
        plotDetailController = nullptr;
    }
}

void MainController::onVcCurrentRangeSelected() {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    auto range = appStatus->getCurrentRanges();
    if (previousCurrentRange.has_value() && previousCurrentRange.value() == range) {
        return;
    }
    previousCurrentRange.emplace(range);

    for (auto controller : controllersWithConsumer) {
        controller->onCurrentRangeChanged();
    }

    chessboardController->onRangeUpdated(appStatus->getCurrentRanges());
    bigPlotController->onRangeUpdated(appStatus->getMaxCurrentRange());
    auto singleChannelControlDw = static_cast <SingleChannelControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWSingleChannelControl));
    singleChannelControlDw->onVcCurrentRangeSelected(); /*! \todo FCON vedere se questo genere di getXXXDw possono essere sostituite con chiamate ai controller */
}

void MainController::onVcVoltageRangeSelected() {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    auto range = appStatus->getVoltageRanges();
    if (previousVoltageRange.has_value() && previousVoltageRange.value() == range) {
        return;
    }
    previousVoltageRange.emplace(range);

    for (auto controller : controllersWithConsumer) {
        controller->onVoltageRangeChanged();
    }

    bigPlotController->onRangeUpdated(appStatus->getMaxVoltageRange());
    auto singleChannelControlDw = static_cast <SingleChannelControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWSingleChannelControl));
    singleChannelControlDw->onVcVoltageRangeSelected(); /*! \todo FCON vedere se questo genere di getXXXDw possono esseresostittuite con chiamate ai controller */
}

void MainController::onCcCurrentRangeSelected() {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    auto range = appStatus->getCurrentRanges();
    if (previousCurrentRange.has_value() && previousCurrentRange.value() == range) {
        return;
    }
    previousCurrentRange.emplace(range);

    for (auto controller : controllersWithConsumer) {
        controller->onCurrentRangeChanged();
    }
    bigPlotController->onRangeUpdated(appStatus->getMaxCurrentRange());
    auto singleChannelControlDw = static_cast <SingleChannelControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWSingleChannelControl));
    singleChannelControlDw->onCcCurrentRangeSelected();
}

void MainController::onCcVoltageRangeSelected() {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    auto range = appStatus->getVoltageRanges();
    if (previousVoltageRange.has_value() && previousVoltageRange.value() == range) {
        return;
    }
    previousVoltageRange.emplace(range);

    for (auto controller : controllersWithConsumer) {
        controller->onVoltageRangeChanged();
    }

    chessboardController->onRangeUpdated(appStatus->getVoltageRanges());
    bigPlotController->onRangeUpdated(appStatus->getMaxVoltageRange());
    auto singleChannelControlDw = static_cast <SingleChannelControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWSingleChannelControl));
    singleChannelControlDw->onCcVoltageRangeSelected(); /*! \todo FCON vedere se questo genere di getXXXDw possono esseresostittuite con chiamate ai controller */
}

void MainController::onVcVoltageFilterSelected(int) {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();
}

void MainController::onCcCurrentFilterSelected(int) {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();
}

void MainController::onSamplingRateSelected(int) {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    Measurement_t meas;
    msgDisp->getSamplingRate(meas);

    for (auto controller : controllersWithConsumer) {
        controller->onSamplingRateChanged(meas);
    }
}

void MainController::onDownsamplingRatioSelected(int) {
    uint32_t ratio;
    msgDisp->getDownsamplingRatio(ratio);

    for (auto controller : controllersWithConsumer) {
        controller->onDownsamplingRatioChanged(ratio);
    }
}

void MainController::onClampingModalitySelected(ClampingModality_t mode) {
    /*! update GUI */
    auto deviceControlDw = static_cast <DeviceControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWDeviceControl));
    deviceControlDw->updateParameters();

    auto protocolDw = static_cast <ProtocolDockWidget *> (mainWindow->getDockWidget(MainWindow::DWProtocol));
    if (protocolDw != nullptr) {
        protocolDw->onSetClampingModality(mode);
    }

    auto multipleChannelDw = static_cast <MultipleChannelControlDockWidget *> (mainWindow->getDockWidget(MainWindow::DWMultipleChannelControl));
    multipleChannelDw->onSetClampingModality(mode);
}

void MainController::startProducer() {
    deviceDataProducer->start();
}

void MainController::stopAndDestroyProducerConsumers() {
    for (auto& controller : controllersWithConsumer) {
        controller->onStopConsuming();
    }
    this->destroyControllers();
    if (deviceDataProducer != nullptr) {
        deviceDataProducer->onStopProducing();
        delete deviceDataProducer;
        deviceDataProducer = nullptr;
    }
    controllersWithConsumer.clear();
}


/*
 * Checks if its time to swith from SplashScreen to
 * Device selection screen.
 */
void MainController::checkReadyToSwitchFromSplash() {

    if (mainWindow->isVisible()) {
        return;
    }

    if (introMinDurationPassed && firstDeviceScanDone) {

        if (this->splash != nullptr) {
            this->splash->hide();
        }

        // Open the device selection screen
        mainWindow->show();

        // Window adjustment
        QCoreApplication::processEvents();
        mainWindow->adjustSize();

        // Screen center
        auto screenGeometry = mainWindow->screen()->geometry();
        mainWindow->move(screenGeometry.center() - mainWindow->rect().center());

    } else if (introMinDurationPassed && !firstDeviceScanDone) {
        this->splash->setMessage("No device found.\nConnect any device to continue.");
    }
}

/* Refesh theme of widgets with QWT plots.
 * Those plots need to be "re-rendered" on theme change.
 * Used for already opened plots that are not affected
 * by QSS reloading.
 */
void MainController::onThemeUpdated() {
    auto bigPlot = mainWindow->getBigPlotWidget();
    auto voltageProtocol = mainWindow->getDockWidget(MainWindow::DWProtocol);

    if (!bigPlot && !voltageProtocol) return;

    QList<QwtPlot*> bigPlots = bigPlot->findChildren<QwtPlot*>();
    QList<QwtPlot*> protocolPlots = voltageProtocol->findChildren<QwtPlot*>();

    for (QwtPlot* plot : (bigPlots + protocolPlots)) {
        // Unpolish/Polish for plot itself
        plot->style()->unpolish(plot);
        plot->style()->polish(plot);

        // Unpolish/Polish canvas
        if (auto canvas = plot->canvas()) {
            canvas->style()->unpolish(canvas);
            canvas->style()->polish(canvas);
        }

        plot->replot();
    }
}

/*
 * Notifies user about calibration status - errors/success.
 */
void MainController::notifyCalibrationStatus(){
    switch (msgDisp->getCalibrationStatus())
    {
    case e384CommLib::ErrorCodes::ErrorCalibrationDirMissing:
        NotificationCenter::getInstance().addNotification("Calibration folder is missing. Loading default values.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationMappingNotOpened:
        NotificationCenter::getInstance().addNotification("Calibration mapping file cannot be opened. Loading default values.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationMappingCorrupted:
        NotificationCenter::getInstance().addNotification("Calibration mapping file is corrupted. Loading default values.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationFileCorrupted:
        NotificationCenter::getInstance().addNotification("Calibration file is corrupted. Loading default values.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationFileMissing:
        NotificationCenter::getInstance().addNotification("Calibration file is missing. Loading default values.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationSoftwareBug:
        NotificationCenter::getInstance().addNotification("Problem encountered in the calibration loading procedure.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationNotLoadedYet:
        NotificationCenter::getInstance().addNotification("Calibration is not loaded yet.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::ErrorCalibrationMappingWrongNumbering:
        NotificationCenter::getInstance().addNotification("Boards numbering in mapping file is wrong.", NOTIFY_WARNING);
        break;

    case e384CommLib::ErrorCodes::Success:
         NotificationCenter::getInstance().addNotification("Calibration successfully loaded.", NOTIFY_INFO);

    default:
        break;
    }
}

void MainController::onFtdiDriverError(QString details) {
    ErrorManager em(ErrorFtdiDriverNotFound,
                    "An FTDI USB device is connected, but the FTDI driver library is not available.\n"
                    "Please install dependancies through Elements Drivers installer.\n\n"
                    "Details: " + details);
}

void MainController::onCyUsbDriverError(QString details) {
    ErrorManager em(ErrorCyUsbDriverNotFound,
                    "An Elements UDB device is connected, but the USB library is not available.\n"
                    "Contact Elements support to receive missing drivers.\n\n"
                    "Details: " + details);
}

void MainController::onOkDriverError(QString details) {
    ErrorManager em(ErrorOkDriverNotFound,
                    "An Opal Kelly USB device is connected, but the Opal Kelly FrontPanel library is not available.\n"
                    "Please install dependancies through Elements Drivers installer.\n\n"
                    "Details: " + details);
}

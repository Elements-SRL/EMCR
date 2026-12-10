#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QDockWidget>
#include <QMenu>
#include <QMenuBar>
#include <QComboBox>
#include <QTimer>
#include <QPushButton>
#include <qscrollarea.h>

#include "messagedispatcher.h"
#include "chessboarddockwidget.h"
#include "devicecontroldockwidget.h"
#include "qstackedwidget.h"
#include "singlechannelcontroldockwidget.h"
#include "multiplechannelcontroldockwidget.h"
#include "boardcontroldockwidget.h"
#include "bigplotwidget.h"
#include "recordsettingsdialog.h"
#include "protocoldockwidget.h"
#include "e384commlib_errorcodes.h"
#include "compensationcontroldockwidget.h"
#include "statearraydockwidget.h"
#include "measurementsoverviewdockwidget.h"
#include "plotpreferencesdialog.h"
#include "ivgraphwidget.h"
#include "spectrumwidget.h"
#include "notificationcenter.h"
#include "notifications/notificationstatuswidget.h"

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow(QWidget * parent = nullptr);
    ~MainWindow();

    typedef enum DockWidgets {
        DWDeviceDetector,
        DWChessboard,
        DWDeviceControl,
        DWSingleChannelControl,
        DWMultipleChannelControl,
        DWBoardControl,
        DWProtocol,
        DWCompensationControl,
        DWStateArray,
        DWMeasurementsOverview,
        DWAutoDeclogger,
        DWTemperatureSensors,
        DWDebug,
        DockWidgetsNum
    } DockWidgets_t;

    void setMessageDispatcher(MessageDispatcher * msgDisp);
    QPushButton * getConnectButton();
    QPushButton * getDisconnectButton();
    QString getSelectedSerialNumber();
    BigPlotWidget * getBigPlotWidget();
    QDockWidget * getDockWidget(DockWidgets_t type);
    RecordSettingsDialog * getRecordSettingsDialog();
    PlotPreferencesDialog * getPlotPreferencesDialog();
    void setDevicesList(std::vector <std::string> devicesList);
    void setConnectedSerial(const QString &serial);
    void setConnecting(bool flag);
    void connectDevice(bool flag, ErrorCodes_t err);
    void showHideConnectedDevice(bool flag);

    void setBigPlotWidget(BigPlotWidget * widget);
    void setDockWidget(DockWidgets_t type, QDockWidget * widget, bool floatingFlag = true, Qt::DockWidgetArea area = Qt::RightDockWidgetArea);
    void setPlotPreferencesDialog(PlotPreferencesDialog * widget);
    void addViewActions();
    void removeViewActions();
    void restoreUISettings();
    void saveUISettings();
    void disconnectDevice();
    void enableRecordingSettings(bool flag);

public slots:
    void onNeedToChangeModelCellMsg(QString msg);
    void onBoardMappingPressed();
    void onBitRateComputed(double bitRate);
    void onOnTimeRead(Measurement_t onTime);

private:
    void updateConnectingText();

    QTimer * connectingTmr = nullptr;   // Animates the "CONNECTING..." text
    int connectingDots = 0;

    typedef enum {
        ResetHwHelpDlg,
        AboutDlg,
        DeviceInfoDlg,
        SupportDlg,
        ReleaseNotesDlg,
        ConfirmExitDlg
    } Dialogs_t;

    void createGuiControls();
    void destroyGuiControls();
    void setupDeviceConnectionGui(QFrame * container);
    void showConnectionInfo(const QString &text, Notification level);
    void clearConnectionInfo();

    MessageDispatcher * msgDisp = nullptr;
    QMenu * menuView = nullptr;
    QMenu * menuRecordings = nullptr;
    QMenu * menuPreferences = nullptr;
    QMenu * menuTheme = nullptr;
    QMenu * menuAdvanced = nullptr;
    QMenu * menuHwReset = nullptr;
    QMenu * menuQuestionMark = nullptr;

    bool interfaceCreated = false;

    QAction * actionRearrangeView = nullptr;
    QAction * actionRecordingSettings = nullptr;

    QAction * actionPlotPreferences = nullptr;
    QAction * actionBoardMapping = nullptr;
    QAction * actionExportCopyableTableHeader = nullptr;

    QAction * actionDarkTheme = nullptr;
    QAction * actionLightTheme = nullptr;
    QActionGroup * themeActionGroup = nullptr;

    QAction * actionUpgradeFw = nullptr;
    QAction * actionHwReset = nullptr;
    QAction * actionHwResetHelp = nullptr;

    QAction * actionAbout = nullptr;
    QAction * actionDeviceInfo = nullptr;
    QAction * actionSupport = nullptr;
    QAction * actionReleaseNotes = nullptr;

    QLabel * deviceConnectedLbl = nullptr;
    QLabel * SRLbl = nullptr;
    Measurement_t * deviceOnTimeElapsed = nullptr;

    QWidget * centralWrapper = nullptr;
    BigPlotWidget * bigPlotW = nullptr;
    RecordSettingsDialog * recordSettingsDialog = nullptr;
    PlotPreferencesDialog * plotPreferencesDlg = nullptr;
    SpectrumWidget * spectrumWidget = nullptr;

    QStackedWidget * connectionDeviceStack = nullptr;
    QFrame * deviceViewer = nullptr;
    QComboBox * devicesComboBox = nullptr;
    QString connectedSerial;  /*!< Serial of the device actually connected (empty when disconnected) */
    QPushButton * connectBtn = nullptr;
    QPushButton * disconnectBtn = nullptr;

    QLabel *connectionInfoLbl = nullptr;
    NotificationStatusWidget *notificationStatusW = nullptr;

    int voltageChannelsNum = 1;
    int currentChannelsNum = 1;
    int totalChannelsNum = voltageChannelsNum+currentChannelsNum;

    QVector <QDockWidget *> dockWidgets;

private slots:
    void onOpenDialog(Dialogs_t type);
    void onRearrangeView();
    void onThemeSelected();

signals:
    void sigModelCellChanged(bool modelCellChanged);
    void sigBoardMappingFileChoosen(QString filename);
    void sigUpgradeFw();
    void sigResetHw();
    void confirmDisconnectDevice();
};
#endif // MAINWINDOW_H

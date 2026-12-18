#ifndef DEVICECONTROLLER_H
#define DEVICECONTROLLER_H

#include <QObject>

#include "devicecontroldockwidget.h"
#include "mainwindow.h"
#include "devicemodel.h"

class DeviceController : public QObject {
    Q_OBJECT

public:
    DeviceController(ApplicationStatus * appStatus, MainWindow * mainWindow);
    ~DeviceController();
    void handleRecording(bool);
    void handleProtocolStatusChanged(bool);

public slots:
    void onVcCurrentRangeSelected(uint16_t chIdx, uint16_t selectedVcCurrentRangeIndex);
    void onVcVoltageRangeSelected(uint16_t selectedVcCurrentRangeIndex);
    void onCcVoltageRangeSelected(uint16_t chIdx, uint16_t selectedCcVoltageRangeIndex);
    void onCcCurrentRangeSelected(uint16_t selectedCcVoltageRangeIndex);
    void onVcVoltageFilterSelected(uint16_t selectedVcVoltageFilterIndex);
    void onCcCurrentFilterSelected(uint16_t selectedCcCurrentFilterIndex);
    void onSamplingRateSelected(uint16_t selectedCcCurrentFilterIndex);
    void onDownsamplingRatioSelected(uint16_t selectedDownsamplingRatioIndex);
    void onDigitalFilterSettingsChanged(Measurement_t cutoffrequency, bool lowPassFlag, int order, bool activeFlag);
    void onClampingModalitySelected(ClampingModality_t mode);
    void onCustomFlagSelected(uint32_t customFlagIdx, bool flag);
    void onCustomOptionSelected(uint32_t customOptionIdx, int idx);
    void onCustomDoubleChanged(uint32_t customDoubleIdx, double value);
    void onDownsamplingToggleClicked(bool checked);

private:
    std::vector<ClampingModality_t> clampingModalities;
    std::vector <RangedMeasurement_t> vcCurrentRanges;
    std::vector <RangedMeasurement_t> vcVoltageRanges;
    std::vector <RangedMeasurement_t> ccCurrentRanges;
    std::vector <RangedMeasurement_t> ccVoltageRanges;
    std::vector <Measurement_t> vcVoltageFilters;
    std::vector <Measurement_t> ccCurrentFilters;
    std::vector <Measurement_t> samplingRates;

    ApplicationStatus * appStatus = nullptr;
    MainWindow * mainWindow;
    DeviceModel * model = nullptr;
    DeviceControlDockWidget * deviceControlDockWidget = nullptr;
    bool recording = false;
    bool protocolRunning = false;
    bool calcDefaultStatus(int, bool);

signals:
    void sigVcCurrentRangeSelected();
    void sigVcVoltageRangeSelected();
    void sigCcCurrentRangeSelected();
    void sigCcVoltageRangeSelected();
    void sigVcVoltageFilterSelected(int idx);
    void sigCcCurrentFilterSelected(int idx);
    void sigSamplingRateSelected(int idx);
    void sigDownsamplingRatioSelected(int idx);
    void sigClampingModalitySelected(ClampingModality_t mode);
};
#endif // DEVICECONTROLLER_H

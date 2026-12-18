#include "devicemodel.h"
#include "notificationcenter.h"

DeviceModel::DeviceModel(ApplicationStatus * appStatus, DeviceControlDockWidget * view) :
    QObject(),
    view(view),
    appStatus(appStatus) {

    appStatus->getMessageDispatcher()->getSamplingRatesFeatures(samplingRates);

    samplingRate = samplingRates[0];
    samplingRate.convertValue(DIG_FILT_CUTOFF_FREQ_UNIT_PFX);
    finalSamplingRate = samplingRate;
    maxCutoffFrequency = finalSamplingRate/4.0;
    cutoffFrequency = maxCutoffFrequency;

    view->digFiltCutoffFreqSbx->setDecimals(3);
    auto finalSamplingRateUnit = QString::fromStdString(finalSamplingRate.getFullUnit());
    view->cutoffLbl->setText(view->cutoffLbl->text() + " (" + finalSamplingRateUnit + ")");
    view->digFiltCutoffFreqSbx->setRange(1.0/finalSamplingRateMultiplier, maxCutoffFrequency.value);
    view->digFiltCutoffFreqSbx->setValue(cutoffFrequency.value);
    digFiltOrder = view->digFiltOrderSbx->value();

    this->updateDownsamplingAndFilteringSettings();

    connect(view, &DeviceControlDockWidget::sigSamplingRateSelected, this, &DeviceModel::onSamplingrateSelected);
    connect(view->downsamplingRatioSbx, &QSpinBox::editingFinished, this, &DeviceModel::onDownsamplingRatioChanged);
    connect(view->digFiltBtn, &ActivationButton::clicked, this, &DeviceModel::onDigFiltEnabled);
    connect(view->digFiltTypeCbx, QOverload <int>::of(&QComboBox::currentIndexChanged), this, &DeviceModel::onDigFiltSettingsChanged);
    connect(view->digFiltCutoffFreqSbx, &QSpinBox::editingFinished, this, &DeviceModel::onDigFiltSettingsChanged);
    connect(view->digFiltOrderSbx, QOverload <int>::of(&QSpinBox::valueChanged), this, &DeviceModel::onDigFiltSettingsChanged);
}

void DeviceModel::onSamplingrateSelected(int idx) {
    if (samplingRate == samplingRates[idx]) {
        return;
    }
    samplingRate = samplingRates[idx];
    samplingRate.convertValue(DIG_FILT_CUTOFF_FREQ_UNIT_PFX);
    finalSamplingRate = samplingRate / (double)downsamplingRatio;
    this->updateDownsamplingAndFilteringSettings();
}

void DeviceModel::onDownsamplingRatioChanged() {
    if (downsamplingRatio == view->downsamplingRatioSbx->value()) {
        return;
    }
    downsamplingRatio = view->downsamplingRatioSbx->value();
    downsamplingFlag = downsamplingRatio > 1;
    finalSamplingRate = samplingRate/(double)downsamplingRatio;
    this->updateDownsamplingAndFilteringSettings();
    emit sigDownsamplingRatioSelected(downsamplingRatio);
}

void DeviceModel::onDigFiltEnabled() {
    if (digFiltEnabledFlag == view->digFiltBtn->isChecked()) {
        return;
    }
    digFiltEnabledFlag = view->digFiltBtn->isChecked();
    digFiltEnabledUserFlag = digFiltEnabledFlag;
    this->updateDownsamplingAndFilteringSettings();
    emit sigDigitalFilterChanged(cutoffFrequency, digFiltLowPassFlag, digFiltOrder, digFiltEnabledFlag);
}

void DeviceModel::onDigFiltSettingsChanged() {
    if (cutoffFrequency.value == view->digFiltCutoffFreqSbx->value()
            && (digFiltLowPassFlag == (view->digFiltTypeCbx->currentIndex() == 0))
            && digFiltOrder == view->digFiltOrderSbx->value()) {
        return;
    }
    cutoffFrequency = {view->digFiltCutoffFreqSbx->value(), DIG_FILT_CUTOFF_FREQ_UNIT_PFX, "Hz"};
    digFiltLowPassFlag = view->digFiltTypeCbx->currentIndex() == 0;
    digFiltLowPassUserFlag = digFiltLowPassFlag;
    digFiltOrder = view->digFiltOrderSbx->value();
    this->updateDownsamplingAndFilteringSettings();
    emit sigDigitalFilterChanged(cutoffFrequency, digFiltLowPassFlag, digFiltOrder, digFiltEnabledFlag);
}

void DeviceModel::updateDownsamplingAndFilteringSettings() {
    if (downsamplingFlag) {
        if (!digFiltEnabledFlag) {
            digFiltEnabledFlag = true;
            view->digFiltBtn->setChecked(true);
        }
        view->digFiltBtn->setEnabled(false);
        if (!digFiltLowPassFlag) {
            digFiltLowPassFlag = true;
            view->digFiltTypeCbx->setCurrentIndex(0);
        }
        view->digFiltTypeCbx->setEnabled(false);
    }
    else {
        view->digFiltBtn->setEnabled(true);
        if (digFiltEnabledUserFlag != digFiltEnabledFlag) {
            digFiltEnabledFlag = digFiltEnabledUserFlag;
            view->digFiltBtn->setChecked(digFiltEnabledFlag);
        }
        view->digFiltTypeCbx->setEnabled(true);
        if (digFiltLowPassUserFlag != digFiltLowPassFlag) {
            digFiltLowPassFlag = digFiltLowPassUserFlag;
            view->digFiltTypeCbx->setCurrentIndex(digFiltLowPassFlag ? 0 : 1);
        }
    }

    maxCutoffFrequency = finalSamplingRate/4.0;
    auto finalBandwith = Measurement();
    if (digFiltEnabledFlag) {
        if (cutoffFrequency > maxCutoffFrequency) {
            maxCutoffFrequency.convertValue(cutoffFrequency.prefix);
            cutoffFrequency.value = maxCutoffFrequency.value;
            view->digFiltCutoffFreqSbx->setValue(cutoffFrequency.value);
        }
        view->digFiltCutoffFreqSbx->setRange(1.0/finalSamplingRateMultiplier, maxCutoffFrequency.value);

        if (digFiltLowPassFlag) {
            view->finalBandwidthLbl->setText(QString::fromStdString("0 - " + cutoffFrequency.niceLabel()));
            finalBandwith = cutoffFrequency;
        }
        else {
            view->finalBandwidthLbl->setText(QString::fromStdString(cutoffFrequency.niceLabel() + " - " + maxCutoffFrequency.niceLabel()));
            finalBandwith = maxCutoffFrequency;
        }
    }
    else {
        view->finalBandwidthLbl->setText(QString::fromStdString("0 - " + maxCutoffFrequency.niceLabel()));
        finalBandwith = maxCutoffFrequency;
    }
    view->finalSamplingRateLbl->setText(QString::fromStdString(finalSamplingRate.niceLabel()));

    // Check on final bandwidth & sampling rate ratio
    if(finalBandwith <= (samplingRate/10)){
        NotificationCenter::getInstance().addNotification("The sampling rate is significantly higher than the final bandwidth. For optimal performance, keep the sampling rate to 5× the bandwidth or less; higher rates degrade performance without improving signal quality.", NOTIFY_INFO);
    }
}

#include "usbspeeddialog.h"
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>

UsbSpeedDialog::UsbSpeedDialog(QString details, QWidget* parent):
    MessageDialog("Low USB connection speed", false, parent) {

    this->setMinimumSize(380, 160);
    mainVl->setContentsMargins(20, 25, 20, 15);
    mainVl->setSpacing(15);

    /*! details comes from e384commLib (MessageDispatcher::getUsbSpeedStatus) */
    QLabel* msgLbl = new QLabel(details + "\n\nDo you want to connect anyway?");
    msgLbl->setObjectName("dlgExitMsg");
    msgLbl->setWordWrap(true);
    msgLbl->setFixedWidth(360);
    msgLbl->setAlignment(Qt::AlignCenter);
    mainVl->addWidget(msgLbl, 0, Qt::AlignHCenter);

    QHBoxLayout* buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);

    QPushButton* cancelBtn = new QPushButton("Cancel");
    cancelBtn->setObjectName("dlgCancelBtn");
    cancelBtn->setCursor(Qt::PointingHandCursor);
    cancelBtn->setDefault(true); /*!< Enter does not connect by mistake */

    QPushButton* connectBtn = new QPushButton("Connect anyway");
    connectBtn->setObjectName("dlgProceedBtn");
    connectBtn->setCursor(Qt::PointingHandCursor);
    connectBtn->setAutoDefault(false);

    buttonLayout->addWidget(cancelBtn);
    buttonLayout->addWidget(connectBtn);
    mainVl->addLayout(buttonLayout);

    connect(connectBtn, &QPushButton::clicked, this, &UsbSpeedDialog::onAccepted);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);

    this->centerOnParent(parent);
}

void UsbSpeedDialog::onAccepted() {
    this->accept();
}

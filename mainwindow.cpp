#include "mainwindow.h"
#include "streamer.h"
#include <QLabel>
#include <QLineEdit>
#include <QFormLayout>
#include <QPushButton>
#include <QCheckBox>
#include <QTimer>
MainWindow::MainWindow(QWidget *parent) : QWidget(parent) {
    setWindowTitle("PipeCast");
    auto *layout = new QFormLayout(this);
    serverLineEdit = new QLineEdit(this);
    portLineEdit = new QLineEdit("8000",this);
    userLineEdit = new QLineEdit("source",this);
    passwordLineEdit = new QLineEdit(this);
    mountPointLineEdit = new QLineEdit("/pipecast.ogg",this);
    targetLineEdit = new QLineEdit(this);
    targetLineEdit->setPlaceholderText("Default source, or PipeWire node name");
    monitor = new QCheckBox("Capture a sink's monitor ports",this);
    autoConnect = new QCheckBox("Automatically connect to the selected or default source",this);
    passwordLineEdit->setEchoMode(QLineEdit::Password);
    layout->addRow("Icecast server:",serverLineEdit);
    layout->addRow("Port:",portLineEdit);
    layout->addRow("User:",userLineEdit);
    layout->addRow("Password:",passwordLineEdit);
    layout->addRow("Mount point:",mountPointLineEdit);
    layout->addRow("PipeWire target:",targetLineEdit);
    layout->addRow(monitor);
    layout->addRow(autoConnect);
    startButton = new QPushButton("Start streaming",this);
    stopButton = new QPushButton("Stop streaming",this);
    connect(startButton,&QPushButton::clicked,this,&MainWindow::startStreaming);
    connect(stopButton,&QPushButton::clicked,this,&MainWindow::stopStreaming);
    layout->addRow(startButton,stopButton);
    statusLabel=new QLabel("Stopped",this);
    statusLabel->setWordWrap(true);
    layout->addRow("Status:",statusLabel);
    auto *timer=new QTimer(this);
    connect(timer,&QTimer::timeout,this,&MainWindow::refreshStatus);
    timer->start(200);
    refreshStatus();
}
void MainWindow::startStreaming() {
    const auto host=serverLineEdit->text().trimmed().toStdString();
    const auto port=portLineEdit->text().trimmed().toStdString();
    const auto user=userLineEdit->text().toStdString();
    const auto password=passwordLineEdit->text().toStdString();
    const auto mount=mountPointLineEdit->text().trimmed().toStdString();
    const auto target=targetLineEdit->text().trimmed().toStdString();
    startStream(host.c_str(),port.c_str(),user.c_str(),password.c_str(),mount.c_str(),target.c_str(),monitor->isChecked(),autoConnect->isChecked());
    refreshStatus();
}
void MainWindow::stopStreaming(){stopStream();refreshStatus();}
void MainWindow::refreshStatus(){
    const bool active=streamRunning();
    startButton->setEnabled(!active);
    stopButton->setEnabled(active);
    statusLabel->setText(QString::fromStdString(streamStatus()));
}

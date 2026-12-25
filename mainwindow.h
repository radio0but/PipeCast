#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QWidget>
class QLineEdit;
class QCheckBox;
class QPushButton;
class QLabel;
class MainWindow : public QWidget {
    Q_OBJECT
public:
    MainWindow(QWidget *parent = nullptr);
private slots:
    void startStreaming();
    void stopStreaming();
    void refreshStatus();
private:
    QLineEdit *serverLineEdit,*portLineEdit,*userLineEdit,*passwordLineEdit,*mountPointLineEdit,*targetLineEdit;
    QCheckBox *monitor,*autoConnect;
    QPushButton *startButton,*stopButton;
    QLabel *statusLabel;
};
#endif

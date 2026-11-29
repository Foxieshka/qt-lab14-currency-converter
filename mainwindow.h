#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QString>
#include <QWidget>

#include "ratecache.h"
#include "ratetable.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;
class RateClient;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void updateRates();
    void onRatesFetched(const RateTable &table);
    void onFetchFailed(const QString &message);

    void exportJson();
    void exportXml();
    void compareFormats();
    void importRates();
    void browseImportFile();

    void updateConversion();
    void onRateRowClicked(int row, int column);

private:
    void setupUi();
    void setupConnections();
    void loadInitialRates();
    void fillTable();
    void fillCurrencyCombos();

    void exportFormat(const QString &format);
    bool writeExport(const QString &format, QString *path, qint64 *size,
                     double *writeMs, QString *error);
    double measureParseTime(const QByteArray &data, const QString &format) const;
    void updateCompareRow(const QString &format, qint64 size, double writeMs,
                          double readMs);

    void setBusy(bool busy);
    void setStatus(const QString &text, const QString &color);
    void setCacheBadge(const QString &text, const QString &kind,
                       const QString &tooltip = QString());
    void setImportPath(const QString &path);
    void showErrorDialog(const QString &title, const QString &text);
    void log(const QString &line);
    QString money(double value) const;

    RateClient *m_client = nullptr;
    RateCache m_cache;
    RateTable m_table;

    QPushButton *m_updateButton = nullptr;
    QPushButton *m_exportJsonButton = nullptr;
    QPushButton *m_exportXmlButton = nullptr;
    QPushButton *m_compareButton = nullptr;
    QPushButton *m_importButton = nullptr;
    QPushButton *m_browseButton = nullptr;

    QLabel *m_badge = nullptr;
    QLabel *m_sourceLabel = nullptr;
    QLabel *m_resultLabel = nullptr;
    QLabel *m_rateHint = nullptr;
    QLabel *m_status = nullptr;
    QLabel *m_compareHint = nullptr;
    QLabel *m_dataPathLabel = nullptr;

    QTableWidget *m_ratesTable = nullptr;
    QTableWidget *m_compareTable = nullptr;
    QLineEdit *m_amountEdit = nullptr;
    QLineEdit *m_importPathEdit = nullptr;
    QComboBox *m_fromCombo = nullptr;
    QComboBox *m_toCombo = nullptr;
    QPlainTextEdit *m_log = nullptr;
};

#endif // MAINWINDOW_H

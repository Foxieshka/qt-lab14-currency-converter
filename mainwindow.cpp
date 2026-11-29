#include "mainwindow.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QDoubleValidator>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSaveFile>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "rateclient.h"
#include "rateprovider.h"

namespace {

const QString kGreen = QStringLiteral("#1e6b3a");
const QString kRed = QStringLiteral("#8a1c1c");
const QString kOrange = QStringLiteral("#8a5a00");
const QString kBlue = QStringLiteral("#1f4e79");

QString nativePath(const QString &path)
{
    return QDir::toNativeSeparators(path);
}

QTableWidgetItem *makeItem(const QString &text, Qt::Alignment alignment)
{
    auto *item = new QTableWidgetItem(text);
    item->setTextAlignment(alignment);
    return item;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
    , m_client(new RateClient(this))
{
    setupUi();
    setupConnections();

    const QString dataDir = RateCache::dataDirectory();
    m_dataPathLabel->setText(
        QStringLiteral("Каталог данных: %1 · кэш: %2")
            .arg(nativePath(dataDir), QFileInfo(m_cache.filePath()).fileName()));

    log(QStringLiteral("[INIT] приложение запущено, каталог данных: %1")
            .arg(nativePath(dataDir)));
    log(QStringLiteral("[NET] источник курсов: %1").arg(RateClient::endpoint()));

    loadInitialRates();

    setImportPath(nativePath(dataDir + QStringLiteral("/exports/currency_rates.json")));
}

void MainWindow::setupUi()
{
    setObjectName(QStringLiteral("mainWindow"));
    setAttribute(Qt::WA_StyledBackground, true);
    setWindowTitle(QStringLiteral("Конвертер валют — лабораторная 14"));
    resize(1180, 900);
    setMinimumSize(1060, 820);

    QFont appFont(QStringLiteral("Segoe UI"));
    appFont.setPointSize(10);
    setFont(appFont);

    setStyleSheet(QStringLiteral(R"(
QWidget#mainWindow { background-color: #eef2f7; }
QLabel#title { font-size: 20pt; font-weight: 600; color: #12324f; }
QLabel#subtitle { color: #52606d; font-size: 9pt; }
QLabel#panelCaption { font-size: 11pt; font-weight: 600; color: #17324d; }
QLabel#hint { color: #6b7a8c; font-size: 8pt; }
QLabel#sourceLabel { color: #52606d; font-size: 9pt; }
QLabel#status { background: #ffffff; border: 1px solid #d5dee8; border-radius: 8px;
                padding: 8px 12px; font-size: 10pt; }
QLabel#resultValue { color: #17324d; font-size: 23pt; font-weight: 600; }
QLabel#pathLabel { color: #7b8794; font-size: 8pt; }
QFrame#panel { background: #ffffff; border: 1px solid #d5dee8; border-radius: 10px; }
QLineEdit { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px;
            padding: 6px 9px; font-size: 10pt; color: #1f2933; }
QLineEdit:focus { border: 1px solid #2f6f9f; }
QComboBox { background: #ffffff; border: 1px solid #cbd5e1; border-radius: 6px;
            padding: 5px 8px; font-size: 10pt; color: #1f2933; }
QComboBox:focus { border: 1px solid #2f6f9f; }
QComboBox QAbstractItemView { background: #ffffff; border: 1px solid #cbd5e1;
                              color: #1f2933;
                              selection-background-color: #dbeaf7; selection-color: #17324d; }
QPushButton { background: #ffffff; border: 1px solid #c3ceda; border-radius: 6px;
              padding: 7px 12px; color: #1f2933; }
QPushButton:hover { background: #f4f8fc; }
QPushButton:disabled { color: #9aa5b1; background: #f1f5f9; }
QPushButton#primaryButton { background: #2f6f9f; color: #ffffff;
                            border: 1px solid #2a618b; font-weight: 600; }
QPushButton#primaryButton:hover { background: #3a7fae; }
QPushButton#primaryButton:disabled { background: #9db8cc; border-color: #9db8cc; }
QTableWidget { background: #ffffff; color: #1f2933; border: 1px solid #d5dee8;
               border-radius: 8px; gridline-color: #e4ebf2;
               alternate-background-color: #f7fafd;
               selection-background-color: #dbeaf7; selection-color: #17324d;
               font-size: 10pt; }
QTableWidget::item { color: #1f2933; padding: 2px 6px; }
QHeaderView::section { background: #f4f8fc; border: none;
                       border-bottom: 1px solid #d5dee8; padding: 5px 6px;
                       color: #52606d; font-weight: 600; }
QPlainTextEdit { background: #0f1b2a; color: #d7e3ee; border: 1px solid #24384f;
                 border-radius: 8px; font-family: Consolas; font-size: 9pt; }
QMessageBox { background-color: #ffffff; }
QMessageBox QLabel { color: #1f2933; font-size: 10pt; }
QMessageBox QPushButton { background: #ffffff; border: 1px solid #c3ceda;
                          border-radius: 6px; padding: 6px 20px; color: #1f2933;
                          min-width: 64px; }
QMessageBox QPushButton:hover { background: #f4f8fc; }
)"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 14, 20, 10);
    root->setSpacing(9);

    auto *title = new QLabel(QStringLiteral("Конвертер валют"), this);
    title->setObjectName(QStringLiteral("title"));
    auto *subtitle = new QLabel(
        QStringLiteral("JSON и XML: QJsonDocument, QXmlStreamWriter/Reader, "
                       "кэш курсов в QStandardPaths со сроком давности 1 час"),
        this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    root->addWidget(title);
    root->addWidget(subtitle);

    auto *updateRow = new QHBoxLayout;
    updateRow->setSpacing(10);
    m_updateButton = new QPushButton(QStringLiteral("Обновить курсы"), this);
    m_updateButton->setObjectName(QStringLiteral("primaryButton"));
    m_updateButton->setCursor(Qt::PointingHandCursor);
    m_updateButton->setDefault(true);

    m_badge = new QLabel(this);
    m_badge->setObjectName(QStringLiteral("cacheBadge"));
    m_sourceLabel = new QLabel(this);
    m_sourceLabel->setObjectName(QStringLiteral("sourceLabel"));

    updateRow->addWidget(m_updateButton);
    updateRow->addWidget(m_badge);
    updateRow->addStretch(1);
    updateRow->addWidget(m_sourceLabel);
    root->addLayout(updateRow);

    auto *exportRow = new QHBoxLayout;
    exportRow->setSpacing(8);
    m_exportJsonButton = new QPushButton(QStringLiteral("Экспорт JSON"), this);
    m_exportXmlButton = new QPushButton(QStringLiteral("Экспорт XML"), this);
    m_compareButton = new QPushButton(QStringLiteral("Сравнить форматы"), this);
    auto *importCaption = new QLabel(QStringLiteral("Файл импорта:"), this);
    importCaption->setObjectName(QStringLiteral("hint"));
    m_importPathEdit = new QLineEdit(this);
    m_importPathEdit->setObjectName(QStringLiteral("importPathEdit"));
    m_importPathEdit->setPlaceholderText(
        QStringLiteral("путь к JSON- или XML-файлу с курсами"));
    m_importPathEdit->setClearButtonEnabled(true);
    m_browseButton = new QPushButton(QStringLiteral("Обзор…"), this);
    m_importButton = new QPushButton(QStringLiteral("Импорт"), this);
    for (QPushButton *button : {m_exportJsonButton, m_exportXmlButton, m_compareButton,
                                m_browseButton, m_importButton})
        button->setCursor(Qt::PointingHandCursor);

    exportRow->addWidget(m_exportJsonButton);
    exportRow->addWidget(m_exportXmlButton);
    exportRow->addWidget(m_compareButton);
    exportRow->addSpacing(6);
    exportRow->addWidget(importCaption);
    exportRow->addWidget(m_importPathEdit, 1);
    exportRow->addWidget(m_browseButton);
    exportRow->addWidget(m_importButton);
    root->addLayout(exportRow);

    auto *content = new QHBoxLayout;
    content->setSpacing(12);

    auto *leftColumn = new QVBoxLayout;
    leftColumn->setSpacing(6);
    auto *tableCaption = new QLabel(
        QStringLiteral("Курсы валют (рублей за одну единицу)"), this);
    tableCaption->setObjectName(QStringLiteral("panelCaption"));
    m_ratesTable = new QTableWidget(0, 3, this);
    m_ratesTable->setObjectName(QStringLiteral("ratesTable"));
    m_ratesTable->setHorizontalHeaderLabels(
        {QStringLiteral("Код"), QStringLiteral("Название"), QStringLiteral("Курс, ₽")});
    m_ratesTable->verticalHeader()->hide();
    m_ratesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ratesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ratesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_ratesTable->setAlternatingRowColors(true);
    m_ratesTable->setShowGrid(false);
    m_ratesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_ratesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_ratesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_ratesTable->horizontalHeader()->setHighlightSections(false);
    leftColumn->addWidget(tableCaption);
    leftColumn->addWidget(m_ratesTable, 1);
    content->addLayout(leftColumn, 1);

    auto *rightColumn = new QVBoxLayout;
    rightColumn->setSpacing(10);

    auto *converterPanel = new QFrame(this);
    converterPanel->setObjectName(QStringLiteral("panel"));
    auto *converterLayout = new QVBoxLayout(converterPanel);
    converterLayout->setContentsMargins(14, 12, 14, 12);
    converterLayout->setSpacing(8);

    auto *converterCaption = new QLabel(QStringLiteral("Конвертер суммы"), converterPanel);
    converterCaption->setObjectName(QStringLiteral("panelCaption"));
    converterLayout->addWidget(converterCaption);

    auto *amountRow = new QHBoxLayout;
    amountRow->setSpacing(8);
    auto *amountCaption = new QLabel(QStringLiteral("Сумма"), converterPanel);
    amountCaption->setObjectName(QStringLiteral("hint"));
    m_amountEdit = new QLineEdit(converterPanel);
    m_amountEdit->setObjectName(QStringLiteral("amountEdit"));
    m_amountEdit->setText(QStringLiteral("100"));
    m_amountEdit->setPlaceholderText(QStringLiteral("например 100"));
    auto *validator = new QDoubleValidator(0.0, 1000000000.0, 2, m_amountEdit);
    validator->setNotation(QDoubleValidator::StandardNotation);
    validator->setLocale(QLocale::c());
    m_amountEdit->setValidator(validator);
    amountRow->addWidget(amountCaption);
    amountRow->addWidget(m_amountEdit, 1);
    converterLayout->addLayout(amountRow);

    auto *currencyRow = new QHBoxLayout;
    currencyRow->setSpacing(6);
    m_fromCombo = new QComboBox(converterPanel);
    m_fromCombo->setObjectName(QStringLiteral("fromCombo"));
    auto *arrow = new QLabel(QStringLiteral("→"), converterPanel);
    arrow->setObjectName(QStringLiteral("panelCaption"));
    arrow->setAlignment(Qt::AlignCenter);
    arrow->setFixedWidth(20);
    m_toCombo = new QComboBox(converterPanel);
    m_toCombo->setObjectName(QStringLiteral("toCombo"));
    currencyRow->addWidget(m_fromCombo, 1);
    currencyRow->addWidget(arrow);
    currencyRow->addWidget(m_toCombo, 1);
    converterLayout->addLayout(currencyRow);

    m_resultLabel = new QLabel(QStringLiteral("—"), converterPanel);
    m_resultLabel->setObjectName(QStringLiteral("resultValue"));
    m_resultLabel->setWordWrap(true);
    converterLayout->addWidget(m_resultLabel);

    m_rateHint = new QLabel(
        QStringLiteral("Расчёт выполняется автоматически при вводе суммы."), converterPanel);
    m_rateHint->setObjectName(QStringLiteral("hint"));
    m_rateHint->setWordWrap(true);
    converterLayout->addWidget(m_rateHint);
    rightColumn->addWidget(converterPanel);

    auto *comparePanel = new QFrame(this);
    comparePanel->setObjectName(QStringLiteral("panel"));
    auto *compareLayout = new QVBoxLayout(comparePanel);
    compareLayout->setContentsMargins(14, 12, 14, 12);
    compareLayout->setSpacing(8);
    auto *compareCaption = new QLabel(QStringLiteral("Сравнение форматов"), comparePanel);
    compareCaption->setObjectName(QStringLiteral("panelCaption"));
    compareLayout->addWidget(compareCaption);

    m_compareTable = new QTableWidget(2, 4, comparePanel);
    m_compareTable->setObjectName(QStringLiteral("compareTable"));
    m_compareTable->setHorizontalHeaderLabels({QStringLiteral("Формат"),
                                               QStringLiteral("Размер, байт"),
                                               QStringLiteral("Запись, мс"),
                                               QStringLiteral("Чтение, мс")});
    m_compareTable->verticalHeader()->hide();
    m_compareTable->verticalHeader()->setDefaultSectionSize(26);
    m_compareTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_compareTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_compareTable->setFocusPolicy(Qt::NoFocus);
    m_compareTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_compareTable->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_compareTable->setFixedHeight(88);
    m_compareTable->setItem(0, 0, makeItem(QStringLiteral("JSON"),
                                           Qt::AlignLeft | Qt::AlignVCenter));
    m_compareTable->setItem(1, 0, makeItem(QStringLiteral("XML"),
                                           Qt::AlignLeft | Qt::AlignVCenter));
    for (int row = 0; row < 2; ++row) {
        for (int column = 1; column < 4; ++column)
            m_compareTable->setItem(row, column, makeItem(QStringLiteral("—"),
                                                          Qt::AlignRight | Qt::AlignVCenter));
    }
    compareLayout->addWidget(m_compareTable);

    m_compareHint = new QLabel(
        QStringLiteral("Нажмите «Сравнить форматы»: приложение запишет оба файла, "
                       "измерит размер, время записи и среднее время разбора."),
        comparePanel);
    m_compareHint->setObjectName(QStringLiteral("hint"));
    m_compareHint->setWordWrap(true);
    compareLayout->addWidget(m_compareHint);
    rightColumn->addWidget(comparePanel);
    rightColumn->addStretch(1);

    content->addLayout(rightColumn);
    root->addLayout(content, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("status"));
    m_status->setWordWrap(true);
    m_status->setMinimumHeight(48);
    m_status->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    root->addWidget(m_status);

    auto *logCaption = new QLabel(QStringLiteral("Журнал qDebug"), this);
    logCaption->setObjectName(QStringLiteral("hint"));
    m_log = new QPlainTextEdit(this);
    m_log->setObjectName(QStringLiteral("log"));
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(600);
    m_log->setFixedHeight(112);
    m_log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    root->addWidget(logCaption);
    root->addWidget(m_log);

    m_dataPathLabel = new QLabel(this);
    m_dataPathLabel->setObjectName(QStringLiteral("pathLabel"));
    m_dataPathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    root->addWidget(m_dataPathLabel);
}

void MainWindow::setupConnections()
{
    connect(m_updateButton, &QPushButton::clicked, this, &MainWindow::updateRates);
    connect(m_exportJsonButton, &QPushButton::clicked, this, &MainWindow::exportJson);
    connect(m_exportXmlButton, &QPushButton::clicked, this, &MainWindow::exportXml);
    connect(m_compareButton, &QPushButton::clicked, this, &MainWindow::compareFormats);
    connect(m_importButton, &QPushButton::clicked, this, &MainWindow::importRates);
    connect(m_browseButton, &QPushButton::clicked, this, &MainWindow::browseImportFile);
    connect(m_amountEdit, &QLineEdit::textChanged, this, &MainWindow::updateConversion);
    connect(m_fromCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::updateConversion);
    connect(m_toCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::updateConversion);
    connect(m_ratesTable, &QTableWidget::cellClicked, this, &MainWindow::onRateRowClicked);
    connect(m_client, &RateClient::ratesFetched, this, &MainWindow::onRatesFetched);
    connect(m_client, &RateClient::fetchFailed, this, &MainWindow::onFetchFailed);
}

void MainWindow::loadInitialRates()
{
    const CachedRates cached = m_cache.load();
    if (cached.valid) {
        m_table = cached.table;
        fillTable();
        fillCurrencyCombos();

        const QString age = RateCache::formatAge(cached.ageSeconds);
        if (cached.fresh) {
            setCacheBadge(QStringLiteral("кэш свежий, %1").arg(age), QStringLiteral("fresh"),
                          nativePath(m_cache.filePath()));
            setStatus(QStringLiteral("Загружен свежий кэш: %1 назад, источник «%2», валют: %3. "
                                     "Кэш моложе одного часа, поэтому используется без запроса.")
                          .arg(age, m_table.source())
                          .arg(m_table.count()),
                      kGreen);
            log(QStringLiteral("[CACHE] свежий кэш: %1 валют, возраст %2, источник %3")
                    .arg(m_table.count())
                    .arg(age, m_table.source()));
        } else {
            setCacheBadge(QStringLiteral("кэш устарел, %1").arg(age), QStringLiteral("stale"),
                          nativePath(m_cache.filePath()));
            setStatus(QStringLiteral("Кэш устарел: данные сохранены %1 назад, срок давности — "
                                     "1 час. Показаны сохранённые курсы, нажмите «Обновить курсы».")
                          .arg(age),
                      kOrange);
            log(QStringLiteral("[CACHE] кэш устарел: возраст %1 (срок давности 3600 с)")
                    .arg(age));
        }
    } else {
        m_table = RateProvider::builtInTable();
        fillTable();
        fillCurrencyCombos();
        setCacheBadge(QStringLiteral("встроенные курсы"), QStringLiteral("builtin"));
        setStatus(QStringLiteral("Кэш пуст — показаны встроенные демонстрационные курсы. "
                                 "Нажмите «Обновить курсы», чтобы получить данные ЦБ РФ."),
                  kOrange);
        if (!cached.error.isEmpty())
            log(QStringLiteral("[CACHE] кэш не прочитан: %1").arg(cached.error));
        else
            log(QStringLiteral("[CACHE] кэш пуст: файла %1 нет")
                    .arg(nativePath(m_cache.filePath())));
        log(QStringLiteral("[DATA] загружены встроенные курсы: %1 валют").arg(m_table.count()));
    }
}

void MainWindow::fillTable()
{
    const QVector<CurrencyRate> rates = m_table.rates();
    const QLocale russian(QLocale::Russian);
    QSignalBlocker blocker(m_ratesTable);
    m_ratesTable->setRowCount(rates.size());
    for (int row = 0; row < rates.size(); ++row) {
        const CurrencyRate &currency = rates.at(row);
        m_ratesTable->setItem(row, 0, makeItem(currency.code, Qt::AlignCenter));
        m_ratesTable->setItem(row, 1, makeItem(currency.name, Qt::AlignLeft | Qt::AlignVCenter));
        m_ratesTable->setItem(row, 2, makeItem(russian.toString(
                                                   currency.rate, 'f',
                                                   currency.rate < 0.01 ? 6 : 4),
                                               Qt::AlignRight | Qt::AlignVCenter));
    }

    QString source = m_table.source().isEmpty() ? QStringLiteral("неизвестен") : m_table.source();
    QString label = QStringLiteral("Источник: %1").arg(source);
    if (!m_table.updatedText().isEmpty())
        label += QStringLiteral(" · на %1").arg(m_table.updatedText());
    label += QStringLiteral(" · валют: %1").arg(m_table.count());
    m_sourceLabel->setText(label);
}

void MainWindow::fillCurrencyCombos()
{
    const QString previousFrom = m_fromCombo->currentData().toString();
    const QString previousTo = m_toCombo->currentData().toString();
    const QVector<CurrencyRate> rates = m_table.rates();

    QSignalBlocker fromBlocker(m_fromCombo);
    QSignalBlocker toBlocker(m_toCombo);
    m_fromCombo->clear();
    m_toCombo->clear();
    for (const CurrencyRate &currency : rates) {
        const QString label = QStringLiteral("%1 — %2").arg(currency.code, currency.name);
        m_fromCombo->addItem(label, currency.code);
        m_toCombo->addItem(label, currency.code);
    }

    const auto selectCurrency = [](QComboBox *combo, const QString &code) {
        const int index = combo->findData(code);
        combo->setCurrentIndex(index >= 0 ? index : (combo->count() > 0 ? 0 : -1));
    };
    selectCurrency(m_fromCombo,
                   previousFrom.isEmpty() ? QStringLiteral("USD") : previousFrom);
    selectCurrency(m_toCombo, previousTo.isEmpty() ? QStringLiteral("RUB") : previousTo);

    updateConversion();
}

void MainWindow::updateRates()
{
    if (m_client->isBusy())
        return;
    setBusy(true);
    m_updateButton->setText(QStringLiteral("Обновление…"));
    log(QStringLiteral("[NET] GET %1").arg(RateClient::endpoint()));
    setStatus(QStringLiteral("Запрос официальных курсов ЦБ РФ… Данные придут по сети; "
                             "если сети нет, приложение покажет встроенные курсы."),
              kBlue);
    m_client->fetch();
}

void MainWindow::onRatesFetched(const RateTable &table)
{
    setBusy(false);
    m_table = table;
    fillTable();
    fillCurrencyCombos();

    QString cacheError;
    if (m_cache.save(m_table, &cacheError)) {
        log(QStringLiteral("[CACHE] курсы сохранены: %1")
                .arg(nativePath(m_cache.filePath())));
        setCacheBadge(QStringLiteral("свежие данные"), QStringLiteral("fresh"),
                      nativePath(m_cache.filePath()));
    } else {
        log(QStringLiteral("[CACHE] не удалось сохранить кэш: %1").arg(cacheError));
        setCacheBadge(QStringLiteral("свежие данные · кэш не записан"),
                      QStringLiteral("builtin"));
    }

    log(QStringLiteral("[DATA] получено %1 валют, источник: %2")
            .arg(m_table.count())
            .arg(m_table.source()));
    setStatus(QStringLiteral("Курсы обновлены: %1 валют, источник «%2», дата %3. "
                             "Ответ API закэширован в JSON на один час.")
                  .arg(m_table.count())
                  .arg(m_table.source(), m_table.updatedText()),
              kGreen);
}

void MainWindow::onFetchFailed(const QString &message)
{
    setBusy(false);
    log(QStringLiteral("[NET] ошибка: %1").arg(message));
    m_table = RateProvider::builtInTable();
    fillTable();
    fillCurrencyCombos();
    setCacheBadge(QStringLiteral("встроенные курсы"), QStringLiteral("builtin"));
    setStatus(QStringLiteral("Не удалось получить курсы ЦБ РФ: %1\n"
                             "Показаны встроенные демонстрационные курсы — приложение "
                             "остаётся рабочим без сети.").arg(message),
              kOrange);
}

void MainWindow::exportJson()
{
    exportFormat(QStringLiteral("json"));
}

void MainWindow::exportXml()
{
    exportFormat(QStringLiteral("xml"));
}

void MainWindow::exportFormat(const QString &format)
{
    QString path;
    QString error;
    qint64 size = 0;
    double writeMs = 0.0;
    if (!writeExport(format, &path, &size, &writeMs, &error)) {
        log(QStringLiteral("[EXPORT] ошибка: %1").arg(error));
        setStatus(QStringLiteral("Экспорт не выполнен: %1").arg(error), kRed);
        showErrorDialog(QStringLiteral("Ошибка экспорта"), error);
        return;
    }

    setImportPath(nativePath(path));
    updateCompareRow(format, size, writeMs, -1.0);
    log(QStringLiteral("[EXPORT] %1: %2 байт за %3 мс → %4")
            .arg(format.toUpper(), QString::number(size),
                 QString::number(writeMs, 'f', 2), nativePath(path)));
    setStatus(QStringLiteral("Экспорт %1 выполнен: %2 байт, запись %3 мс. Файл: %4")
                  .arg(format.toUpper(), QString::number(size),
                       QString::number(writeMs, 'f', 2), nativePath(path)),
              kGreen);
}

bool MainWindow::writeExport(const QString &format, QString *path, qint64 *size,
                             double *writeMs, QString *error)
{
    const QString directory = RateCache::dataDirectory() + QStringLiteral("/exports");
    if (!QDir().mkpath(directory)) {
        *error = QStringLiteral("Не удалось создать каталог для экспорта: %1")
                     .arg(nativePath(directory));
        return false;
    }
    const QString filePath =
        directory + QStringLiteral("/currency_rates.") + format;

    QElapsedTimer timer;
    timer.start();
    const QByteArray payload = format == QStringLiteral("json")
                                   ? m_table.toJsonDocument()
                                   : m_table.toXmlDocument();
    if (payload.isEmpty()) {
        *error = QStringLiteral("Сериализация вернула пустой документ.");
        return false;
    }

    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly)) {
        *error = QStringLiteral("Не удалось открыть файл %1: %2")
                     .arg(nativePath(filePath), file.errorString());
        return false;
    }
    if (file.write(payload) != payload.size() || !file.commit()) {
        *error = QStringLiteral("Не удалось записать файл %1: %2")
                     .arg(nativePath(filePath), file.errorString());
        return false;
    }

    *writeMs = static_cast<double>(timer.nsecsElapsed()) / 1000000.0;
    *size = payload.size();
    *path = filePath;
    return true;
}

double MainWindow::measureParseTime(const QByteArray &data, const QString &format) const
{
    const int iterations = 200;
    QElapsedTimer timer;
    timer.start();
    for (int i = 0; i < iterations; ++i) {
        RateTable table;
        QString error;
        if (format == QStringLiteral("json"))
            RateTable::fromJsonBytes(data, &table, &error);
        else
            RateTable::fromXmlBytes(data, &table, &error);
    }
    return static_cast<double>(timer.nsecsElapsed()) / 1000000.0 / iterations;
}

void MainWindow::compareFormats()
{
    if (m_table.isEmpty()) {
        showErrorDialog(QStringLiteral("Сравнение форматов"),
                        QStringLiteral("Таблица курсов пуста — сначала обновите курсы."));
        return;
    }
    setBusy(true);

    QString jsonPath;
    QString xmlPath;
    QString error;
    qint64 jsonSize = 0;
    qint64 xmlSize = 0;
    double jsonWrite = 0.0;
    double xmlWrite = 0.0;
    const bool jsonOk = writeExport(QStringLiteral("json"), &jsonPath, &jsonSize,
                                    &jsonWrite, &error);
    const bool xmlOk = jsonOk && writeExport(QStringLiteral("xml"), &xmlPath, &xmlSize,
                                             &xmlWrite, &error);
    if (!jsonOk || !xmlOk) {
        setBusy(false);
        log(QStringLiteral("[COMPARE] ошибка: %1").arg(error));
        setStatus(QStringLiteral("Сравнение не выполнено: %1").arg(error), kRed);
        showErrorDialog(QStringLiteral("Ошибка сравнения форматов"), error);
        return;
    }

    QFile jsonFile(jsonPath);
    QFile xmlFile(xmlPath);
    if (!jsonFile.open(QIODevice::ReadOnly) || !xmlFile.open(QIODevice::ReadOnly)) {
        setBusy(false);
        const QString message = QStringLiteral("Не удалось перечитать экспортированные файлы.");
        log(QStringLiteral("[COMPARE] ошибка: %1").arg(message));
        setStatus(QStringLiteral("Сравнение не выполнено: %1").arg(message), kRed);
        showErrorDialog(QStringLiteral("Ошибка сравнения форматов"), message);
        return;
    }
    const QByteArray jsonData = jsonFile.readAll();
    const QByteArray xmlData = xmlFile.readAll();
    jsonFile.close();
    xmlFile.close();

    const double jsonRead = measureParseTime(jsonData, QStringLiteral("json"));
    const double xmlRead = measureParseTime(xmlData, QStringLiteral("xml"));
    updateCompareRow(QStringLiteral("json"), jsonSize, jsonWrite, jsonRead);
    updateCompareRow(QStringLiteral("xml"), xmlSize, xmlWrite, xmlRead);

    m_compareHint->setText(
        QStringLiteral("JSON: %1 байт, чтение %2 мс; XML: %3 байт, чтение %4 мс "
                       "(среднее за 200 прогонов). JSON читается кодом через "
                       "QJsonDocument, XML — потоково через QXmlStreamReader.")
            .arg(QString::number(jsonSize), QString::number(jsonRead, 'f', 3),
                 QString::number(xmlSize), QString::number(xmlRead, 'f', 3)));

    setImportPath(nativePath(jsonPath));
    log(QStringLiteral("[COMPARE] JSON: %1 байт, запись %2 мс, чтение %3 мс")
            .arg(QString::number(jsonSize), QString::number(jsonWrite, 'f', 2),
                 QString::number(jsonRead, 'f', 3)));
    log(QStringLiteral("[COMPARE] XML: %1 байт, запись %2 мс, чтение %3 мс")
            .arg(QString::number(xmlSize), QString::number(xmlWrite, 'f', 2),
                 QString::number(xmlRead, 'f', 3)));
    setStatus(QStringLiteral("Сравнение готово: JSON %1 байт / %2 мс, XML %3 байт / %4 мс "
                             "(чтение). Файлы лежат в каталоге exports.")
                  .arg(QString::number(jsonSize), QString::number(jsonRead, 'f', 3),
                       QString::number(xmlSize), QString::number(xmlRead, 'f', 3)),
              kGreen);
    setBusy(false);
}

void MainWindow::updateCompareRow(const QString &format, qint64 size, double writeMs,
                                  double readMs)
{
    const int row = format == QStringLiteral("json") ? 0 : 1;
    const auto setCell = [this, row](int column, const QString &text) {
        QTableWidgetItem *item = m_compareTable->item(row, column);
        if (!item) {
            item = new QTableWidgetItem;
            m_compareTable->setItem(row, column, item);
        }
        item->setText(text);
        item->setTextAlignment(column == 0 ? (Qt::AlignLeft | Qt::AlignVCenter)
                                           : (Qt::AlignRight | Qt::AlignVCenter));
    };
    setCell(0, format.toUpper());
    setCell(1, size >= 0 ? QString::number(size) : QStringLiteral("—"));
    setCell(2, writeMs >= 0.0 ? QString::number(writeMs, 'f', 2) : QStringLiteral("—"));
    setCell(3, readMs >= 0.0 ? QString::number(readMs, 'f', 3) : QStringLiteral("—"));
}

void MainWindow::importRates()
{
    const QString entered = m_importPathEdit->text().trimmed();
    if (entered.isEmpty()) {
        showErrorDialog(QStringLiteral("Импорт курсов"),
                        QStringLiteral("Укажите путь к JSON- или XML-файлу с курсами."));
        return;
    }
    // Относительный путь (например, exports\currency_rates.json) разрешается
    // от каталога данных приложения; абсолютный используется как есть.
    QString path = entered;
    if (QFileInfo(path).isRelative())
        path = RateCache::dataDirectory() + QLatin1Char('/') + QDir::fromNativeSeparators(path);
    const QString displayPath = nativePath(entered);
    QFile file(path);
    if (!file.exists()) {
        log(QStringLiteral("[IMPORT] файл не найден: %1").arg(displayPath));
        setStatus(QStringLiteral("Импорт не выполнен: файл не найден — %1")
                      .arg(displayPath),
                  kRed);
        showErrorDialog(QStringLiteral("Файл не найден"),
                        QStringLiteral("Файл «%1» не существует.\n\n"
                                       "Проверьте путь или сначала выполните экспорт.")
                            .arg(displayPath));
        return;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        const QString message = QStringLiteral("Не удалось открыть файл «%1»: %2")
                                    .arg(displayPath, file.errorString());
        log(QStringLiteral("[IMPORT] ошибка чтения: %1").arg(message));
        setStatus(QStringLiteral("Импорт не выполнен: %1").arg(message), kRed);
        showErrorDialog(QStringLiteral("Ошибка чтения файла"), message);
        return;
    }
    const QByteArray data = file.readAll();
    file.close();

    if (data.trimmed().isEmpty()) {
        log(QStringLiteral("[IMPORT] файл пуст: %1").arg(displayPath));
        setStatus(QStringLiteral("Импорт не выполнен: файл «%1» пуст.").arg(displayPath),
                  kRed);
        showErrorDialog(QStringLiteral("Пустой файл"),
                        QStringLiteral("Файл «%1» не содержит данных.").arg(displayPath));
        return;
    }

    const QString format = RateTable::detectFormat(data);
    if (format.isEmpty()) {
        log(QStringLiteral("[IMPORT] неизвестный формат файла: %1").arg(displayPath));
        setStatus(QStringLiteral("Импорт не выполнен: неизвестный формат файла."), kRed);
        showErrorDialog(QStringLiteral("Неизвестный формат"),
                        QStringLiteral("Файл «%1» не похож ни на JSON (начинается с «{»), "
                                       "ни на XML (начинается с «<»).")
                            .arg(displayPath));
        return;
    }

    RateTable table;
    QString error;
    const bool ok = format == QStringLiteral("json")
                        ? RateTable::fromJsonBytes(data, &table, &error)
                        : RateTable::fromXmlBytes(data, &table, &error);
    if (!ok) {
        log(QStringLiteral("[IMPORT] ошибка формата: %1").arg(error));
        setStatus(QStringLiteral("Импорт не выполнен: %1").arg(error), kRed);
        showErrorDialog(QStringLiteral("Ошибка формата файла"),
                        QStringLiteral("%1\n\nФайл: %2").arg(error, displayPath));
        return;
    }

    m_table = table;
    fillTable();
    fillCurrencyCombos();
    setCacheBadge(QStringLiteral("импорт %1").arg(format.toUpper()),
                  QStringLiteral("import"), displayPath);
    log(QStringLiteral("[IMPORT] загружено %1 курсов из %2 (%3)")
            .arg(m_table.count())
            .arg(displayPath, format.toUpper()));
    setStatus(QStringLiteral("Импорт %1 выполнен: %2 валют, источник «%3».")
                  .arg(format.toUpper())
                  .arg(m_table.count())
                  .arg(m_table.source()),
              kGreen);
}

void MainWindow::browseImportFile()
{
    const QString startDir = RateCache::dataDirectory() + QStringLiteral("/exports");
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("Файл курсов"), startDir,
        QStringLiteral("Курсы валют (*.json *.xml);;JSON (*.json);;XML (*.xml)"));
    if (!path.isEmpty())
        setImportPath(nativePath(path));
}

void MainWindow::updateConversion()
{
    const QString text = m_amountEdit->text().trimmed();
    if (text.isEmpty()) {
        m_resultLabel->setText(QStringLiteral("—"));
        m_rateHint->setText(QStringLiteral("Введите сумму — расчёт выполняется автоматически."));
        return;
    }
    bool amountOk = false;
    const double amount = QLocale::c().toDouble(text, &amountOk);
    if (!amountOk || amount < 0.0) {
        m_resultLabel->setText(QStringLiteral("—"));
        m_rateHint->setText(QStringLiteral("QDoubleValidator допускает только число: "
                                           "не более двух знаков после запятой."));
        return;
    }
    const QString from = m_fromCombo->currentData().toString();
    const QString to = m_toCombo->currentData().toString();
    bool ok = false;
    const double result = m_table.convert(amount, from, to, &ok);
    if (!ok) {
        m_resultLabel->setText(QStringLiteral("—"));
        m_rateHint->setText(QStringLiteral("В таблице нет курса для выбранной пары валют."));
        return;
    }
    const QString symbol = to == QStringLiteral("RUB") ? QStringLiteral("₽") : to;
    m_resultLabel->setText(QStringLiteral("%1 %2").arg(money(result), symbol));

    const double unit = m_table.rateFor(from) / m_table.rateFor(to);
    m_rateHint->setText(QStringLiteral("1 %1 = %2 %3 · сумма: %4 %1")
                            .arg(from, money(unit), symbol, money(amount)));
}

void MainWindow::onRateRowClicked(int row, int column)
{
    if (column < 0)
        return;
    const QTableWidgetItem *item = m_ratesTable->item(row, 0);
    if (!item)
        return;
    const QString code = item->text();
    const int index = m_fromCombo->findData(code);
    if (index < 0)
        return;
    m_fromCombo->setCurrentIndex(index);
    updateConversion();
}

void MainWindow::setBusy(bool busy)
{
    for (QPushButton *button : {m_updateButton, m_exportJsonButton, m_exportXmlButton,
                                m_compareButton, m_importButton, m_browseButton})
        button->setEnabled(!busy);
    if (!busy)
        m_updateButton->setText(QStringLiteral("Обновить курсы"));
}

void MainWindow::setStatus(const QString &text, const QString &color)
{
    QPalette palette = m_status->palette();
    palette.setColor(QPalette::WindowText, QColor(color));
    m_status->setPalette(palette);
    m_status->setText(text);
}

void MainWindow::setCacheBadge(const QString &text, const QString &kind,
                               const QString &tooltip)
{
    QString background;
    QString foreground;
    QString border;
    if (kind == QStringLiteral("fresh")) {
        background = QStringLiteral("#e4f5ea");
        foreground = QStringLiteral("#1e6b3a");
        border = QStringLiteral("#a9d9bb");
    } else if (kind == QStringLiteral("stale")) {
        background = QStringLiteral("#fdecec");
        foreground = QStringLiteral("#8a1c1c");
        border = QStringLiteral("#efb8b8");
    } else if (kind == QStringLiteral("import")) {
        background = QStringLiteral("#e8f0fb");
        foreground = QStringLiteral("#1f4e79");
        border = QStringLiteral("#b5cbe8");
    } else {
        background = QStringLiteral("#fff3cd");
        foreground = QStringLiteral("#7a5b00");
        border = QStringLiteral("#f0d27a");
    }
    m_badge->setText(text);
    m_badge->setStyleSheet(QStringLiteral(
                               "QLabel { background: %1; color: %2; border: 1px solid %3; "
                               "border-radius: 8px; padding: 3px 9px; font-size: 9pt; }")
                               .arg(background, foreground, border));
    m_badge->setToolTip(tooltip);
}

void MainWindow::setImportPath(const QString &path)
{
    const QString dataDirectory = QDir::cleanPath(RateCache::dataDirectory());
    const QString cleaned = QDir::cleanPath(path);
    QString display = cleaned;
    if (cleaned.startsWith(dataDirectory + QLatin1Char('/')))
        display = cleaned.mid(dataDirectory.size() + 1);
    m_importPathEdit->setText(QDir::toNativeSeparators(display));
    m_importPathEdit->setCursorPosition(0);
    m_importPathEdit->setToolTip(nativePath(path));
}

void MainWindow::showErrorDialog(const QString &title, const QString &text)
{
    auto *box = new QMessageBox(QMessageBox::Critical, title, text, QMessageBox::Ok, this);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->setWindowModality(Qt::WindowModal);
    // Диалог поднимается над остальными окнами: сообщение об ошибке
    // не должно теряться за другим приложением.
    box->setWindowFlag(Qt::WindowStaysOnTopHint, true);
    box->open();
}

void MainWindow::log(const QString &line)
{
    qDebug().noquote() << line;
    m_log->appendPlainText(line);
}

QString MainWindow::money(double value) const
{
    return QLocale(QLocale::Russian).toString(value, 'f', 2);
}


#include "CPU.h"
#include "Assembler.h"

#include <QApplication>
#include <QMainWindow>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableView>
#include <QAbstractTableModel>
#include <QHeaderView>
#include <QAbstractItemView>
#include <QFileDialog>
#include <QMessageBox>
#include <QSpinBox>
#include <QColor>
#include <QBrush>
#include <QStatusBar>
#include <QString>

#include <vector>
#include <utility>
#include <cstdint>
#include <exception>


// ============================================
// ДЕКОДИРОВАНИЕ МАШИННОЙ КОМАНДЫ
// ============================================

QString decodeInstruction(uint16_t instruction)
{
    if (instruction & 0x8000) {
        return QString("PUSH %1").arg(instruction & 0x7FFF);
    }

    switch (instruction) {
        case 0x0001: return "ADD";
        case 0x0002: return "SUB";
        case 0x0003: return "DUP";
        case 0x0004: return "DROP";
        case 0x0005: return "SWAP";
        case 0x0006: return "READ";
        case 0x0007: return "WRITE";
        case 0x0008: return "JMP";
        case 0x0009: return "JNZ";
        case 0x000A: return "HALT";
        case 0x000B: return "MUL";
        case 0x000D: return "ADC";
        case 0x000E: return "SXT";
        default: return "UNKNOWN";
    }
}


// ============================================
// МОДЕЛЬ ОПЕРАТИВНОЙ ПАМЯТИ
// ============================================

class MemoryTableModel : public QAbstractTableModel
{
private:
    CPU& cpu;

public:
    explicit MemoryTableModel(
        CPU& processor,
        QObject* parent = nullptr
    )
        : QAbstractTableModel(parent),
          cpu(processor)
    {
    }

    // Количество строк соответствует размеру памяти
    int rowCount(
        const QModelIndex& parent = QModelIndex()
    ) const override
    {
        if (parent.isValid()) {
            return 0;
        }

        return 65536;
    }

    // Адрес и два представления одного 16-битного слова
    int columnCount(
        const QModelIndex& parent = QModelIndex()
    ) const override
    {
        if (parent.isValid()) {
            return 0;
        }

        return 3;
    }

    // Получение данных непосредственно из памяти CPU
    QVariant data(
        const QModelIndex& index,
        int role = Qt::DisplayRole
    ) const override
    {
        if (!index.isValid()) {
            return QVariant();
        }

        if (index.row() < 0 || index.row() >= 65536) {
            return QVariant();
        }

        uint16_t address =
            static_cast<uint16_t>(index.row());

        // Отображение адреса и значения
        if (role == Qt::DisplayRole) {

            if (index.column() == 0) {
                return QString("0x") +
                       QString("%1")
                           .arg(address, 4, 16, QChar('0'))
                           .toUpper();
            }

            if (index.column() == 1) {
                return QString::number(cpu.readWord(address));
            }
            if (index.column() == 2) {
                return QString::number(static_cast<int16_t>(cpu.readWord(address)));
            }
        }

        // Выделение адреса следующей команды
        if (role == Qt::BackgroundRole) {
            if (address == cpu.getPC()) {
                return QBrush(QColor(200, 220, 255));
            }
        }

        // Цвет текста выделенной строки
        if (role == Qt::ForegroundRole) {
            if (address == cpu.getPC()) {
                return QBrush(Qt::black);
            }
        }

        // Выравнивание текста по центру
        if (role == Qt::TextAlignmentRole) {
            return static_cast<int>(Qt::AlignCenter);
        }

        return QVariant();
    }

    // Названия столбцов
    QVariant headerData(
        int section,
        Qt::Orientation orientation,
        int role = Qt::DisplayRole
    ) const override
    {
        if (role == Qt::DisplayRole &&
            orientation == Qt::Horizontal) {

            if (section == 0) {
                return "Address";
            }

            if (section == 1) {
                return "Value";
            }
            if (section == 2) {
                return "Signed";
            }
        }

        return QVariant();
    }

    // Обновление отображаемых данных
    void refresh()
    {
        emit dataChanged(
            index(0, 0),
            index(65535, 2)
        );
    }
};


// ============================================
// ГЛАВНАЯ ФУНКЦИЯ
// ============================================

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    CPU cpu;
    Assembler assembler;

    bool programLoaded = false;

    // Количество выполненных инструкций
    uint64_t executedSteps = 0;

    // Сохранение исходного состояния программы
    // для последующего сброса
    std::vector<std::pair<uint16_t, uint16_t>> loadedProgram;

    QMainWindow window;

    window.setWindowTitle("CPU Emulator - Variant 16");
    window.resize(1200, 800);

    auto* centralWidget = new QWidget(&window);
    auto* mainLayout = new QVBoxLayout(centralWidget);


    // ========================================
    // ПАНЕЛЬ УПРАВЛЕНИЯ
    // ========================================

    auto* controlLayout = new QHBoxLayout();

    auto* loadButton = new QPushButton("Load program");
    auto* stepButton = new QPushButton("Step");
    auto* runButton = new QPushButton("Run");
    auto* resetButton = new QPushButton("Reset");

    stepButton->setEnabled(false);
    runButton->setEnabled(false);
    resetButton->setEnabled(false);

    controlLayout->addWidget(loadButton);
    controlLayout->addWidget(stepButton);
    controlLayout->addWidget(runButton);
    controlLayout->addWidget(resetButton);
    controlLayout->addStretch();

    mainLayout->addLayout(controlLayout);


    // ========================================
    // ОСНОВНАЯ ОБЛАСТЬ ИНТЕРФЕЙСА
    // ========================================

    auto* contentLayout = new QHBoxLayout();
    auto* leftLayout = new QVBoxLayout();


    // ========================================
    // РЕГИСТРЫ ПРОЦЕССОРА
    // ========================================

    auto* registerGroup = new QGroupBox("CPU Registers");
    auto* registerLayout = new QFormLayout(registerGroup);

    auto* pcLabel = new QLabel("0");
    auto* irLabel = new QLabel("0");
    auto* spLabel = new QLabel("0");
    auto* flagsLabel = new QLabel("0");
    auto* haltedLabel = new QLabel("No");
    auto* stepsLabel = new QLabel("0");

    registerLayout->addRow("PC:", pcLabel);
    registerLayout->addRow("IR:", irLabel);
    registerLayout->addRow("SP:", spLabel);
    registerLayout->addRow("FLAGS:", flagsLabel);
    registerLayout->addRow("Halted:", haltedLabel);
    registerLayout->addRow("Executed steps:", stepsLabel);

    leftLayout->addWidget(registerGroup);


    // ========================================
    // ВЫПОЛНЕННАЯ МАШИННАЯ КОМАНДА
    // ========================================

    auto* instructionGroup =
        new QGroupBox("Last Executed Instruction (IR)");

    auto* instructionLayout =
        new QFormLayout(instructionGroup);

    auto* machineCodeLabel = new QLabel("-");
    auto* assemblyLabel = new QLabel("-");
    auto* opcodeLabel = new QLabel("-");
    auto* operandLabel = new QLabel("-");

    instructionLayout->addRow(
        "Machine code:", machineCodeLabel
    );

    instructionLayout->addRow(
        "Assembly:", assemblyLabel
    );

    instructionLayout->addRow(
        "Opcode:", opcodeLabel
    );

    instructionLayout->addRow(
        "Operand:", operandLabel
    );

    leftLayout->addWidget(instructionGroup);


    // ========================================
    // ПРОСМОТР ОПЕРАТИВНОЙ ПАМЯТИ
    // ========================================

    auto* memoryGroup = new QGroupBox("Memory Viewer");
    auto* memoryLayout = new QVBoxLayout(memoryGroup);
    auto* memoryControls = new QHBoxLayout();

    // Поле быстрого перехода к адресу
    auto* addressSpin = new QSpinBox();

    addressSpin->setRange(0, 65535);
    addressSpin->setValue(2048);
    addressSpin->setPrefix("Address: ");

    auto* goToAddressButton =
        new QPushButton("Go to address");

    auto* goToPCButton =
        new QPushButton("Go to PC");

    auto* refreshMemoryButton =
        new QPushButton("Refresh");

    memoryControls->addWidget(addressSpin);
    memoryControls->addWidget(goToAddressButton);
    memoryControls->addWidget(goToPCButton);
    memoryControls->addWidget(refreshMemoryButton);

    memoryLayout->addLayout(memoryControls);

    // Информация о размере оперативной памяти
    auto* memoryInfoLabel =
        new QLabel("Memory: 65536 words | 128 KiB");

    memoryLayout->addWidget(memoryInfoLabel);

    // Создаём таблицу и подключаем модель памяти
    auto* memoryTable = new QTableView();

    auto* memoryModel =
        new MemoryTableModel(cpu, memoryTable);

    memoryTable->setModel(memoryModel);

    memoryTable->horizontalHeader()
        ->setSectionResizeMode(QHeaderView::Stretch);

    memoryTable->verticalHeader()->setVisible(false);

    memoryTable->verticalHeader()
        ->setSectionResizeMode(QHeaderView::Fixed);

    memoryTable->verticalHeader()
        ->setDefaultSectionSize(25);

    memoryTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    memoryTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    // Вертикальная прокрутка по всей памяти
    memoryTable->setVerticalScrollBarPolicy(
        Qt::ScrollBarAlwaysOn
    );

    memoryTable->setVerticalScrollMode(
        QAbstractItemView::ScrollPerItem
    );

    memoryTable->setAlternatingRowColors(true);

    memoryLayout->addWidget(memoryTable);

    leftLayout->addWidget(memoryGroup, 1);


    // ========================================
    // РЕГИСТРОВЫЙ СТЕК
    // ========================================

    auto* stackGroup = new QGroupBox("Register Stack");
    auto* stackLayout = new QVBoxLayout(stackGroup);

    auto* stackTable = new QTableWidget(16, 2);

    stackTable->setHorizontalHeaderLabels(
        {"Register", "Value"}
    );

    stackTable->horizontalHeader()
        ->setSectionResizeMode(QHeaderView::Stretch);

    stackTable->verticalHeader()->setVisible(false);

    stackTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    stackTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    // Создание 16 регистров стека
    for (int i = 0; i < 16; ++i) {

        stackTable->setItem(
            i,
            0,
            new QTableWidgetItem(
                QString("R%1").arg(i)
            )
        );

        stackTable->setItem(
            i,
            1,
            new QTableWidgetItem("EMPTY")
        );
    }

    stackLayout->addWidget(stackTable);

    // Область памяти занимает больше места,
    // чем область регистрового стека
    contentLayout->addLayout(leftLayout, 3);
    contentLayout->addWidget(stackGroup, 2);

    mainLayout->addLayout(contentLayout, 1);


    // ========================================
    // ПЕРЕХОД К АДРЕСУ ПАМЯТИ
    // ========================================

    auto goToAddress = [&](int address) {

        QModelIndex target =
            memoryModel->index(address, 0);

        memoryTable->scrollTo(
            target,
            QAbstractItemView::PositionAtTop
        );
    };


    // ========================================
    // ОБНОВЛЕНИЕ ПАМЯТИ
    // ========================================

    auto updateMemoryView = [&]() {

        memoryModel->refresh();
    };


    // ========================================
    // ОБНОВЛЕНИЕ СОСТОЯНИЯ ПРОЦЕССОРА
    // ========================================

    auto updateCPUView = [&]() {

        // Обновление регистров процессора
        pcLabel->setText(
            QString::number(cpu.getPC())
        );

        irLabel->setText(
            QString::number(cpu.getIR())
        );

        spLabel->setText(
            QString::number(cpu.getSP())
        );

        flagsLabel->setText(
            QString::number(cpu.getFLAGS())
        );

        haltedLabel->setText(
            cpu.isHalted() ? "Yes" : "No"
        );

        stepsLabel->setText(
            QString::number(
                static_cast<qulonglong>(executedSteps)
            )
        );


        // Обновление регистрового стека
        for (int i = 0; i < 16; ++i) {

            auto* item = stackTable->item(i, 1);

            if (i < cpu.getSP()) {

                item->setText(
                    QString::number(cpu.getStackAt(i))
                );

            } else {

                item->setText("EMPTY");
            }

            // Выделение вершины стека
            if (i == 0 && cpu.getSP() > 0) {

                item->setBackground(
                    QColor(200, 255, 200)
                );

                item->setForeground(Qt::black);

            } else {

                item->setBackground(QBrush());
                item->setForeground(QBrush());
            }
        }


        // Отображение последней выполненной команды
        if (!programLoaded || executedSteps == 0) {

            machineCodeLabel->setText("-");
            assemblyLabel->setText("Not executed");
            opcodeLabel->setText("-");
            operandLabel->setText("-");

        } else {

            uint16_t instruction = cpu.getIR();

            machineCodeLabel->setText(
                QString("0x") +
                QString("%1")
                    .arg(instruction, 4, 16, QChar('0'))
                    .toUpper()
            );

            QString assembly =
                decodeInstruction(instruction);

            assemblyLabel->setText(assembly);

            if (instruction & 0x8000) {

                opcodeLabel->setText("PUSH");

                operandLabel->setText(
                    QString::number(
                        instruction & 0x7FFF
                    )
                );

            } else {

                opcodeLabel->setText(assembly);
                operandLabel->setText("-");
            }
        }

        // Обновление содержимого памяти
        updateMemoryView();
    };


    // ========================================
    // ЗАГРУЗКА ПРОГРАММЫ
    // ========================================

    QObject::connect(
        loadButton,
        &QPushButton::clicked,
        [&]() {

            QString filename =
                QFileDialog::getOpenFileName(
                    &window,
                    "Select assembly program",
                    QString(),
                    "Assembly files (*.asm);;All files (*)"
                );

            if (filename.isEmpty()) {
                return;
            }

            try {

                auto words =
                    assembler.assembleFile(
                        filename.toStdString()
                    );

                cpu.reset();

                loadedProgram.clear();
                executedSteps = 0;

                // Загрузка машинных слов в память
                for (const auto& word : words) {

                    loadedProgram.emplace_back(
                        word.address,
                        word.value
                    );

                    cpu.loadWord(
                        word.address,
                        word.value
                    );
                }

                programLoaded = true;

                stepButton->setEnabled(true);
                runButton->setEnabled(true);
                resetButton->setEnabled(true);

                updateCPUView();

                // Переход к области данных
                addressSpin->setValue(2048);
                goToAddress(2048);

                window.statusBar()->showMessage(
                    "Program loaded: " + filename
                );

                QMessageBox::information(
                    &window,
                    "Program loaded",
                    QString("Loaded %1 words")
                        .arg(words.size())
                );

            } catch (const std::exception& e) {

                QMessageBox::critical(
                    &window,
                    "Loading error",
                    e.what()
                );
            }
        }
    );


    // ========================================
    // ПОШАГОВОЕ ВЫПОЛНЕНИЕ
    // ========================================

    QObject::connect(
        stepButton,
        &QPushButton::clicked,
        [&]() {

            if (!programLoaded || cpu.isHalted()) {
                return;
            }

            try {

                cpu.step();

                ++executedSteps;

                updateCPUView();

                if (cpu.isHalted()) {

                    stepButton->setEnabled(false);
                    runButton->setEnabled(false);

                    window.statusBar()->showMessage(
                        "Program halted"
                    );

                } else {

                    window.statusBar()->showMessage(
                        "Instruction executed"
                    );
                }

            } catch (const std::exception& e) {

                updateCPUView();

                stepButton->setEnabled(false);
                runButton->setEnabled(false);

                QMessageBox::critical(
                    &window,
                    "Execution error",
                    e.what()
                );
            }
        }
    );


    // ========================================
    // ВЫПОЛНЕНИЕ ВСЕЙ ПРОГРАММЫ
    // ========================================

    QObject::connect(
        runButton,
        &QPushButton::clicked,
        [&]() {

            if (!programLoaded || cpu.isHalted()) {
                return;
            }

            try {

                // Выполнение программы и подсчёт команд
                executedSteps += cpu.run();

                updateCPUView();

                if (cpu.isHalted()) {

                    stepButton->setEnabled(false);
                    runButton->setEnabled(false);

                    window.statusBar()->showMessage(
                        "Program halted"
                    );
                }

                QMessageBox::information(
                    &window,
                    "Execution finished",

                    QString(
                        "PC: %1\n"
                        "SP: %2\n"
                        "Executed steps: %3\n"
                        "Halted: %4"
                    )
                    .arg(cpu.getPC())
                    .arg(cpu.getSP())
                    .arg(
                        static_cast<qulonglong>(
                            executedSteps
                        )
                    )
                    .arg(
                        cpu.isHalted() ? "Yes" : "No"
                    )
                );

            } catch (const std::exception& e) {

                updateCPUView();

                stepButton->setEnabled(false);
                runButton->setEnabled(false);

                QMessageBox::critical(
                    &window,
                    "Execution error",
                    e.what()
                );
            }
        }
    );


    // ========================================
    // СБРОС ПРОЦЕССОРА
    // ========================================

    QObject::connect(
        resetButton,
        &QPushButton::clicked,
        [&]() {

            if (!programLoaded) {
                return;
            }

            try {

                cpu.reset();

                executedSteps = 0;

                // Восстановление исходных данных программы
                for (const auto& [address, value]
                     : loadedProgram) {

                    cpu.loadWord(address, value);
                }

                updateCPUView();

                stepButton->setEnabled(true);
                runButton->setEnabled(true);

                window.statusBar()->showMessage(
                    "CPU reset"
                );

            } catch (const std::exception& e) {

                QMessageBox::critical(
                    &window,
                    "Reset error",
                    e.what()
                );
            }
        }
    );


    // ========================================
    // КНОПКИ УПРАВЛЕНИЯ ПРОСМОТРОМ ПАМЯТИ
    // ========================================

    // Переход к введённому адресу
    QObject::connect(
        goToAddressButton,
        &QPushButton::clicked,
        [&]() {

            goToAddress(addressSpin->value());
        }
    );

    // Переход к адресу следующей команды
    QObject::connect(
        goToPCButton,
        &QPushButton::clicked,
        [&]() {

            int address = cpu.getPC();

            addressSpin->setValue(address);

            goToAddress(address);
        }
    );

    // Ручное обновление памяти
    QObject::connect(
        refreshMemoryButton,
        &QPushButton::clicked,
        updateMemoryView
    );


    // ========================================
    // ЗАПУСК ГРАФИЧЕСКОГО ИНТЕРФЕЙСА
    // ========================================

    updateCPUView();

    window.setCentralWidget(centralWidget);

    window.statusBar()->showMessage("Ready");

    window.show();

    goToAddress(2048);

    return QApplication::exec();
}

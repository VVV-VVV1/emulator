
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
#include <QHeaderView>
#include <QAbstractItemView>
#include <QFileDialog>
#include <QMessageBox>
#include <QSpinBox>
#include <QColor>
#include <QStatusBar>
#include <QString>

#include <vector>
#include <utility>
#include <cstdint>
#include <exception>

QString decodeInstruction(uint16_t instruction) {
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
        default: return "UNKNOWN";
    }
}

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    CPU cpu;
    Assembler assembler;

    bool programLoaded = false;

    std::vector<std::pair<uint16_t, uint16_t>> loadedProgram;

    QMainWindow window;
    window.setWindowTitle("CPU Emulator - Variant 16");
    window.resize(1100, 750);

    auto *centralWidget = new QWidget(&window);
    auto *mainLayout = new QVBoxLayout(centralWidget);

    // ================= CONTROL PANEL =================

    auto *controlLayout = new QHBoxLayout();

    auto *loadButton = new QPushButton("Load program");
    auto *stepButton = new QPushButton("Step");
    auto *runButton = new QPushButton("Run");
    auto *resetButton = new QPushButton("Reset");

    stepButton->setEnabled(false);
    runButton->setEnabled(false);
    resetButton->setEnabled(false);

    controlLayout->addWidget(loadButton);
    controlLayout->addWidget(stepButton);
    controlLayout->addWidget(runButton);
    controlLayout->addWidget(resetButton);
    controlLayout->addStretch();

    mainLayout->addLayout(controlLayout);

    // ================= MAIN CONTENT =================

    auto *contentLayout = new QHBoxLayout();

    // ================= CPU REGISTERS =================

    auto *leftLayout = new QVBoxLayout();

    auto *registerGroup = new QGroupBox("CPU Registers");
    auto *registerLayout = new QFormLayout(registerGroup);

    auto *pcLabel = new QLabel("0");
    auto *irLabel = new QLabel("0");
    auto *spLabel = new QLabel("0");
    auto *flagsLabel = new QLabel("0");
    auto *haltedLabel = new QLabel("No");

    registerLayout->addRow("PC:", pcLabel);
    registerLayout->addRow("IR:", irLabel);
    registerLayout->addRow("SP:", spLabel);
    registerLayout->addRow("FLAGS:", flagsLabel);
    registerLayout->addRow("Halted:", haltedLabel);

    leftLayout->addWidget(registerGroup);

    // ================= CURRENT INSTRUCTION =================

    auto *instructionGroup =
        new QGroupBox("Current Instruction");

    auto *instructionLayout =
        new QFormLayout(instructionGroup);

    auto *machineCodeLabel = new QLabel("-");
    auto *assemblyLabel = new QLabel("-");
    auto *opcodeLabel = new QLabel("-");
    auto *operandLabel = new QLabel("-");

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

    // ================= MEMORY VIEWER =================

    auto *memoryGroup = new QGroupBox("Memory Viewer");
    auto *memoryLayout = new QVBoxLayout(memoryGroup);

    auto *memoryControls = new QHBoxLayout();

    auto *addressSpin = new QSpinBox();
    addressSpin->setRange(0, 65535);
    addressSpin->setValue(2048);
    addressSpin->setPrefix("Address: ");

    auto *countSpin = new QSpinBox();
    countSpin->setRange(1, 256);
    countSpin->setValue(8);
    countSpin->setPrefix("Cells: ");

    auto *refreshMemoryButton =
        new QPushButton("Refresh memory");

    memoryControls->addWidget(addressSpin);
    memoryControls->addWidget(countSpin);
    memoryControls->addWidget(refreshMemoryButton);

    memoryLayout->addLayout(memoryControls);

    auto *memoryTable = new QTableWidget(0, 2);

    memoryTable->setHorizontalHeaderLabels({
        "Address", "Value"
    });

    memoryTable->horizontalHeader()
        ->setSectionResizeMode(QHeaderView::Stretch);

    memoryTable->verticalHeader()->setVisible(false);

    memoryTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    memoryTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    memoryLayout->addWidget(memoryTable);

    leftLayout->addWidget(memoryGroup, 1);

    // ================= REGISTER STACK =================

    auto *stackGroup = new QGroupBox("Register Stack");
    auto *stackLayout = new QVBoxLayout(stackGroup);

    auto *stackTable = new QTableWidget(16, 2);

    stackTable->setHorizontalHeaderLabels({
        "Register", "Value"
    });

    stackTable->horizontalHeader()
        ->setSectionResizeMode(QHeaderView::Stretch);

    stackTable->verticalHeader()->setVisible(false);

    stackTable->setEditTriggers(
        QAbstractItemView::NoEditTriggers
    );

    stackTable->setSelectionMode(
        QAbstractItemView::NoSelection
    );

    for (int i = 0; i < 16; ++i) {
        stackTable->setItem(
            i, 0,
            new QTableWidgetItem(
                QString("R%1").arg(i)
            )
        );

        stackTable->setItem(
            i, 1,
            new QTableWidgetItem("EMPTY")
        );
    }

    stackLayout->addWidget(stackTable);

    contentLayout->addLayout(leftLayout, 1);
    contentLayout->addWidget(stackGroup, 1);

    mainLayout->addLayout(contentLayout, 1);

    // ================= UPDATE MEMORY =================

    auto updateMemoryView = [&]() {
        int start = addressSpin->value();
        int count = countSpin->value();

        if (count > 65536 - start) {
            count = 65536 - start;
        }

        memoryTable->setRowCount(count);

        for (int i = 0; i < count; ++i) {
            uint16_t address =
                static_cast<uint16_t>(start + i);

            QString addressText =
                QString("0x%1")
                    .arg(address, 4, 16, QChar('0'))
                    .toUpper();

            QString valueText =
                QString::number(cpu.readWord(address));

            memoryTable->setItem(
                i, 0,
                new QTableWidgetItem(addressText)
            );

            memoryTable->setItem(
                i, 1,
                new QTableWidgetItem(valueText)
            );
        }
    };

    // ================= UPDATE CPU =================

    auto updateCPUView = [&]() {
        pcLabel->setText(QString::number(cpu.getPC()));
        irLabel->setText(QString::number(cpu.getIR()));
        spLabel->setText(QString::number(cpu.getSP()));

        flagsLabel->setText(
            QString::number(cpu.getFLAGS())
        );

        haltedLabel->setText(
            cpu.isHalted() ? "Yes" : "No"
        );

        // Register stack
        for (int i = 0; i < 16; ++i) {
            auto *item = stackTable->item(i, 1);

            if (i < cpu.getSP()) {
                item->setText(
                    QString::number(cpu.getStackAt(i))
                );
            } else {
                item->setText("EMPTY");
            }

            if (i == 0 && cpu.getSP() > 0) {
                item->setBackground(
                    QColor(200, 255, 200)
                );
            } else {
                item->setBackground(
                    QColor(Qt::white)
                );
            }
        }

        // Instruction register
        if (!programLoaded) {
            machineCodeLabel->setText("-");
            assemblyLabel->setText("-");
            opcodeLabel->setText("-");
            operandLabel->setText("-");
        } else {
            uint16_t instruction = cpu.getIR();

            machineCodeLabel->setText(
                QString("0x%1")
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

        updateMemoryView();
    };

    // ================= LOAD PROGRAM =================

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
                auto words = assembler.assembleFile(
                    filename.toStdString()
                );

                cpu.reset();
                loadedProgram.clear();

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

    // ================= STEP =================

    QObject::connect(
        stepButton,
        &QPushButton::clicked,
        [&]() {
            if (!programLoaded || cpu.isHalted()) {
                return;
            }

            try {
                cpu.step();

                updateCPUView();

                if (cpu.isHalted()) {
                    stepButton->setEnabled(false);
                    runButton->setEnabled(false);

                    window.statusBar()->showMessage(
                        "Program halted"
                    );
                }

            } catch (const std::exception& e) {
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

    // ================= RUN =================

    QObject::connect(
        runButton,
        &QPushButton::clicked,
        [&]() {
            if (!programLoaded || cpu.isHalted()) {
                return;
            }

            try {
                cpu.run();

                updateCPUView();

                if (cpu.isHalted()) {
                    stepButton->setEnabled(false);
                    runButton->setEnabled(false);
                }

                QMessageBox::information(
                    &window,
                    "Execution finished",
                    QString(
                        "PC: %1\n"
                        "SP: %2\n"
                        "Halted: %3"
                    )
                        .arg(cpu.getPC())
                        .arg(cpu.getSP())
                        .arg(cpu.isHalted() ? "Yes" : "No")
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

    // ================= RESET =================

    QObject::connect(
        resetButton,
        &QPushButton::clicked,
        [&]() {
            if (!programLoaded) {
                return;
            }

            try {
                cpu.reset();

                for (const auto& [address, value] :
                     loadedProgram) {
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

    // ================= MEMORY REFRESH =================

    QObject::connect(
        refreshMemoryButton,
        &QPushButton::clicked,
        updateMemoryView
    );

    QObject::connect(
        addressSpin,
        QOverload<int>::of(&QSpinBox::valueChanged),
        updateMemoryView
    );

    QObject::connect(
        countSpin,
        QOverload<int>::of(&QSpinBox::valueChanged),
        updateMemoryView
    );

    // ================= START =================

    updateCPUView();

    window.setCentralWidget(centralWidget);
    window.statusBar()->showMessage("Ready");
    window.show();

    return QApplication::exec();
}

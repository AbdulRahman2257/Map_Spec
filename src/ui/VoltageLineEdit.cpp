#include "Map_Spec/ui/VoltageLineEdit.h"
#include <QDoubleValidator>
#include <QRegularExpressionValidator>
#include <QFocusEvent>
#include <QDebug>

namespace Map_Spec {
namespace ui {

VoltageLineEdit::VoltageLineEdit(int decimals, QWidget* parent)
    : QLineEdit(parent)
    , m_decimals(decimals)
{
    setupValidator();
    applyNordStyling();
    setPlaceholderText("0.000 V");

    // Connect signal for auto-formatting
    connect(this, &QLineEdit::editingFinished,
            this, &VoltageLineEdit::formatVoltage);
}

void VoltageLineEdit::setupValidator()
{
    // Allow: optional minus, digits, optional decimal, optional digits, optional V
    QRegularExpression regex(QString("^-?\\d*\\.?\\d*\\s*[Vv]?$"));
    QRegularExpressionValidator* validator = new QRegularExpressionValidator(regex, this);
    setValidator(validator);
}

void VoltageLineEdit::applyNordStyling()
{
    setStyleSheet(QString(R"(
        QLineEdit {
            color: #88C0D0;
            font-weight: bold;
            font-size: 11pt;
            font-family: 'Consolas', 'Courier New', monospace;
            background-color: #2E3440;
            border: 2px solid #4C566A;
            border-radius: 4px;
            padding: 4px;
        }
        QLineEdit:focus {
            border: 2px solid #88C0D0;
            background-color: #3B4252;
        }
        QLineEdit::placeholder {
            color: #4C566A;
            font-style: italic;
        }
    )"));
}

void VoltageLineEdit::formatVoltage()
{
    QString text = this->text().trimmed();

    if (text.isEmpty()) {
        return;
    }

    text.remove(QChar('V'), Qt::CaseInsensitive);
    text = text.trimmed();

    bool ok;
    double value = text.toDouble(&ok);

    if (ok) {
        setText(QString("%1 V").arg(value, 0, 'f', m_decimals));
    } else {
        clear();
    }
}

double VoltageLineEdit::getValue() const
{
    QString text = this->text().trimmed();
    text.remove(QChar('V'), Qt::CaseInsensitive);
    text = text.trimmed();

    bool ok;
    double value = text.toDouble(&ok);

    return ok ? value : 0.0;
}

void VoltageLineEdit::setValue(double value)
{
    setText(QString("%1 V").arg(value, 0, 'f', m_decimals));
}

void VoltageLineEdit::focusOutEvent(QFocusEvent* event)
{
    formatVoltage();
    QLineEdit::focusOutEvent(event);
}

} // namespace ui
} // namespace Map_Spec

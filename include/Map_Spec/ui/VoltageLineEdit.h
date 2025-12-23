#ifndef Map_Spec_UI_VOLTAGELINEEDIT_H
#define Map_Spec_UI_VOLTAGELINEEDIT_H

#include <QLineEdit>
#include <QValidator>

namespace Map_Spec {
namespace ui {

/**
 * @brief Custom line edit for voltage input with automatic formatting
 *
 * Features:
 * - Auto-formats to "X.XXX V" on focus loss
 * - Validates numeric input
 */
class VoltageLineEdit : public QLineEdit
{
    Q_OBJECT

public:
    explicit VoltageLineEdit(int decimals = 3, QWidget* parent = nullptr);
    ~VoltageLineEdit() = default;

    /**
     * @brief Get numeric voltage value (without "V" suffix)
     */
    double getValue() const;

    /**
     * @brief Set voltage value programmatically
     */
    void setValue(double value);

protected:
    /**
     * @brief Format on focus out
     */
    void focusOutEvent(QFocusEvent* event) override;

private:
    void setupValidator();
    void applyNordStyling();
    void formatVoltage();

    int m_decimals;
};

} // namespace ui
} // namespace Map_Spec

#endif // Map_Spec_UI_VOLTAGELINEEDIT_H

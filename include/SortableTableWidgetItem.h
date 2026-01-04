#pragma once

#include <QTableWidgetItem>
#include <QDateTime>
#include <QMetaType>

// Custom table widget item for proper sorting
class SortableTableWidgetItem : public QTableWidgetItem {
public:
    SortableTableWidgetItem(const QString& text, int type = Type)
        : QTableWidgetItem(text, type) {}
    
    // Override operator< for proper sorting
    bool operator<(const QTableWidgetItem& other) const override {
        // Try to get numeric value from UserRole
        QVariant thisData = data(Qt::UserRole);
        QVariant otherData = other.data(Qt::UserRole);
        
        // If both have valid data, compare based on type
        if (thisData.isValid() && otherData.isValid()) {
            // Check if it's a QDateTime
            if (thisData.userType() == QMetaType::QDateTime && otherData.userType() == QMetaType::QDateTime) {
                return thisData.toDateTime() < otherData.toDateTime();
            }
            // Check if it's a number
            if (thisData.canConvert<double>() && otherData.canConvert<double>()) {
                return thisData.toDouble() < otherData.toDouble();
            }
        }
        
        // Fallback to text comparison
        return text() < other.text();
    }
};


// SPDX-License-Identifier: GPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz

#pragma once

#include "AfterNightControlsExport.h"

#include <QtWidgets/QTableWidget>

class TableWidget;

class TableWidgetListener
{
public:
    virtual void onRowSelected(TableWidget* sender, int row) {};
    virtual void onColumnClicked(TableWidget* sender, int column) {};
    virtual void onRowDoubleClicked(TableWidget* sender, int row) {};
    virtual void onContextMenuRequested(TableWidget* sender, int row, int col, const QPoint& globalPos) {};
};

class AFTERNIGHTCONTROLS_API TableWidget : public QTableWidget
{
public:
    explicit TableWidget(QWidget* parent = nullptr);
    TableWidget(int rows, int columns, QWidget* parent = nullptr);

    void setEditable(bool enabled);

    void selectRow(int row, bool scrollIfNeeded = true);

    void setRowTextStyle(int row, bool bold, bool italic);

    void highlightRow(int row, const QColor& color);
    void clearHighlightRow(int row);

    // fullupdate: will force the internal cached labels to be updated as well, so after calling updateHeaders() will
    // keep this change IF disabled, the next call to updateHeaders() will overwrite this change
    void setColumnTitle(const int col, const QString& title, const bool fullupdate = true);
    void setRowTitle(const int row, const QString& title /*, const bool fullupdate = true*/);

    void setRowMarked(const int row, bool marked, const QString& marker = "", const QString& tooltip = "");

    void setListener(TableWidgetListener* listener);

    TableWidgetListener* getListener() const;

    void setHeaderLabels(const std::vector<QString>& headers);

    std::vector<QString> getHeaderLabels() const;

    QString getHeaderLabel(const int col) const;

    void updateHeaders();

    // TODO: Make this more customizable
    void setupSelectionColors();

    /// Fits the columns to the table's width, and keeps them fitted: each column the width its contents need, the
    /// stretching one what they leave, its text cut in the middle, and no scrolling sideways. A table whose columns a
    /// person sizes is the default; this one the person does not size.
    ///
    /// @param stretchingColumn the column that takes what the others leave.
    /// @param yieldingColumn the column whose text says enough cut at its end - a date and its time, say - or -1 for
    /// none: where the others leave the stretching column less than `stretchingColumnLeast`, this one gives it its own
    /// width, down to its label's.
    void fitColumnsToWidth(int stretchingColumn, int yieldingColumn = -1);

    /// The width a fitted table's yielding column gives its own up for: the stretching column's label, or enough of its
    /// text's start and end to tell one from another.
    [[nodiscard]] int stretchingColumnLeast() const;

    /// The width a column's contents need; for the yielding column of a fitted table, what it is left with.
    [[nodiscard]] int sizeHintForColumn(int column) const override;

    ~TableWidget();

protected:
private:
    void paintEvent(QPaintEvent* event) override;

    void initialize();

    void onCellClicked(int row, int column);

    void onCellDoubleClicked(int row, int column);

    void onTableContextMenu(const QPoint& pos);

    void onItemSelectionChanged();

    void onColumnClicked(int column);

    TableWidgetListener* m_Listener = nullptr;

    std::vector<QString> m_table_headers;

    bool m_FirstUpdate = true;

    /// The columns of a fitted table that take what is left and that give way; -1 for none.
    int m_stretchingColumn = -1;
    int m_yieldingColumn = -1;
};

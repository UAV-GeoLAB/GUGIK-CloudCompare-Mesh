#include "tools/SettingsDialog.h"

#include "PluginSettings.h"
#include "ScoreColorScale.h"

#include "ui_settings.h"

// qCC_db
#include <ccLog.h>

#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTimer>

namespace
{
    // --- Colour scale breakpoints table ------------------------------------------------------

    enum BreakpointColumn
    {
        ValueColumn = 0, //!< number (edited with a spin box)
        ColorColumn = 1  //!< swatch + #rrggbb, double-click: colour picker
    };

    //! Spin box editor of the value column (the default one has 2 decimals and a huge range)
    class BreakpointValueDelegate : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        QWidget* createEditor( QWidget* parent, const QStyleOptionViewItem& /*option*/, const QModelIndex& /*index*/ ) const override
        {
            auto* editor = new QDoubleSpinBox( parent );
            editor->setFrame( false );
            editor->setDecimals( 3 );
            editor->setRange( -1.0e9, 1.0e9 );
            return editor;
        }
    };

    double ValueAt( const QStandardItemModel& model, int row )
    {
        return model.item( row, ValueColumn )->data( Qt::EditRole ).toDouble();
    }

    QColor ColorAt( const QStandardItemModel& model, int row )
    {
        return model.item( row, ColorColumn )->data( Qt::DecorationRole ).value<QColor>();
    }

    void SetColor( QStandardItem* item, const QColor& color )
    {
        item->setData( color, Qt::DecorationRole ); // swatch
        item->setText( color.name() );
    }

    QList<QStandardItem*> BreakpointRow( double value, const QColor& color )
    {
        auto* valueItem = new QStandardItem;
        valueItem->setData( value, Qt::EditRole ); // a double: sorted as a number
        auto* colorItem = new QStandardItem;
        colorItem->setEditable( false ); // changed with the colour picker
        colorItem->setToolTip( QObject::tr( "Double-click to change the colour" ) );
        SetColor( colorItem, color );
        return { valueItem, colorItem };
    }

    void ShowBreakpoints( QStandardItemModel& model, const QVector<gugik::ScoreBreakpoint>& breakpoints )
    {
        model.removeRows( 0, model.rowCount() );
        for ( const gugik::ScoreBreakpoint& breakpoint : breakpoints )
        {
            model.appendRow( BreakpointRow( breakpoint.value, breakpoint.color ) );
        }
    }

    //! Sorted by value (the table is kept sorted)
    QVector<gugik::ScoreBreakpoint> BreakpointsFromTable( const QStandardItemModel& model )
    {
        QVector<gugik::ScoreBreakpoint> breakpoints;
        for ( int row = 0; row < model.rowCount(); ++row )
        {
            breakpoints.push_back( { ValueAt( model, row ), ColorAt( model, row ) } );
        }
        std::stable_sort( breakpoints.begin(), breakpoints.end(), []( const gugik::ScoreBreakpoint& a, const gugik::ScoreBreakpoint& b ) {
            return a.value < b.value;
        } );
        return breakpoints;
    }

    //! Selected row, or -1
    int SelectedRow( const QTableView* table )
    {
        const QModelIndexList rows = table->selectionModel()->selectedRows();
        return rows.isEmpty() ? -1 : rows.front().row();
    }

    QColor MixColors( const QColor& a, const QColor& b )
    {
        return QColor::fromRgbF( ( a.redF() + b.redF() ) / 2.0, ( a.greenF() + b.greenF() ) / 2.0, ( a.blueF() + b.blueF() ) / 2.0 );
    }

    //! "+": a breakpoint halfway between the selected one and the next one, with the colour in
    //! between; after the last one (one step further, same colour) if it or nothing is selected
    void AddBreakpoint( QTableView* table, QStandardItemModel& model )
    {
        const int rowCount = model.rowCount();
        if ( rowCount == 0 )
        {
            model.appendRow( BreakpointRow( 0.0, Qt::green ) );
            return;
        }
        int row = SelectedRow( table );
        if ( row < 0 )
        {
            row = rowCount - 1;
        }

        double value = 0.0;
        QColor color;
        if ( row + 1 < rowCount )
        {
            value = ( ValueAt( model, row ) + ValueAt( model, row + 1 ) ) / 2.0;
            color = MixColors( ColorAt( model, row ), ColorAt( model, row + 1 ) );
        }
        else
        {
            const double step = ( row > 0 ) ? ValueAt( model, row ) - ValueAt( model, row - 1 ) : 0.0;
            value = ValueAt( model, row ) + ( step > 0.0 ? step : 10.0 );
            color = ColorAt( model, row );
        }

        model.insertRow( row + 1, BreakpointRow( value, color ) );
        table->selectRow( row + 1 );
    }

    // --- Whole dialog ------------------------------------------------------------------------

    void ShowSettings( const Ui::settingDialog& ui, QStandardItemModel& breakpoints, const gugik::PluginSettings& settings )
    {
        ui.useParallelProcessing->setChecked( settings.parallelProcessing );
        ui.numProcessesSpinbox->setValue( settings.processCount );
        // the .ui connections only follow changes of the checkbox: set the initial state here
        ui.numProcessesSpinbox->setEnabled( settings.parallelProcessing );
        ui.numProcessesLabel->setEnabled( settings.parallelProcessing );
        ShowBreakpoints( breakpoints, settings.scoreBreakpoints );
        ui.limitedColumnsCheckbox->setChecked( settings.limitedColumns );
        ui.checkZipExistCheckbox->setChecked( settings.checkZipExists );
        ui.confirmLoadSpinbox->setValue( settings.confirmLoadThreshold );
    }

    gugik::PluginSettings SettingsFromDialog( const Ui::settingDialog& ui, const QStandardItemModel& breakpoints )
    {
        gugik::PluginSettings settings;
        settings.parallelProcessing = ui.useParallelProcessing->isChecked();
        settings.processCount = ui.numProcessesSpinbox->value();
        settings.scoreBreakpoints = BreakpointsFromTable( breakpoints );
        settings.limitedColumns = ui.limitedColumnsCheckbox->isChecked();
        settings.checkZipExists = ui.checkZipExistCheckbox->isChecked();
        settings.confirmLoadThreshold = ui.confirmLoadSpinbox->value();
        return settings;
    }

    QString YesNo( bool value )
    {
        return value ? QString( "yes" ) : QString( "no" );
    }
}

void gugik::EditSettings( QWidget* parent )
{
    QDialog dialog( parent );
    Ui::settingDialog ui;
    ui.setupUi( &dialog );

    ui.numProcessesSpinbox->setRange( 2, MaxProcessCount() ); // 2 .. logical cores
    ui.confirmLoadSpinbox->setRange( 1, MaxConfirmLoadThreshold );

    // --- colour scale breakpoints table ----------------------------------------------------------
    QStandardItemModel breakpoints( 0, 2 );
    breakpoints.setHorizontalHeaderLabels( { QObject::tr( "Value" ), QObject::tr( "Color" ) } );
    QTableView* table = ui.colorscaleTable;
    table->setModel( &breakpoints );
    table->setItemDelegateForColumn( ValueColumn, new BreakpointValueDelegate( table ) );
    table->setSelectionBehavior( QAbstractItemView::SelectRows );
    table->setSelectionMode( QAbstractItemView::SingleSelection );
    table->setEditTriggers( QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed );
    table->verticalHeader()->hide();
    table->horizontalHeader()->setStretchLastSection( true );

    // a value changed: sort again (after the editor has closed), the selection follows the row
    QObject::connect( &breakpoints, &QStandardItemModel::itemChanged, &dialog, [&breakpoints]( QStandardItem* item ) {
        if ( item->column() == ValueColumn )
        {
            QTimer::singleShot( 0, &breakpoints, [&breakpoints]() { breakpoints.sort( ValueColumn, Qt::AscendingOrder ); } );
        }
    } );
    // double-click on a colour: colour picker
    QObject::connect( table, &QTableView::doubleClicked, &dialog, [&dialog, &breakpoints]( const QModelIndex& index ) {
        if ( index.column() != ColorColumn )
        {
            return;
        }
        const QColor color = QColorDialog::getColor( ColorAt( breakpoints, index.row() ), &dialog, QObject::tr( "Breakpoint colour" ) );
        if ( color.isValid() )
        {
            SetColor( breakpoints.item( index.row(), ColorColumn ), color );
        }
    } );

    // "+" / "-": "-" needs a selected row, and a scale keeps at least 2 breakpoints
    const auto updateButtons = [&ui, &breakpoints, table]() {
        ui.removeBreakpointButton->setEnabled( breakpoints.rowCount() > 2 && SelectedRow( table ) >= 0 );
    };
    QObject::connect( ui.addBreakpointButton, &QPushButton::clicked, &dialog, [table, &breakpoints]() { AddBreakpoint( table, breakpoints ); } );
    QObject::connect( ui.removeBreakpointButton, &QPushButton::clicked, &dialog, [table, &breakpoints]() {
        const int row = SelectedRow( table );
        if ( row >= 0 && breakpoints.rowCount() > 2 )
        {
            breakpoints.removeRow( row );
        }
    } );
    QObject::connect( table->selectionModel(), &QItemSelectionModel::selectionChanged, &dialog, updateButtons );
    QObject::connect( &breakpoints, &QStandardItemModel::rowsInserted, &dialog, updateButtons );
    QObject::connect( &breakpoints, &QStandardItemModel::rowsRemoved, &dialog, updateButtons );

    ShowSettings( ui, breakpoints, LoadSettings() );
    table->resizeColumnToContents( ValueColumn );
    updateButtons();

    // --- buttons ---------------------------------------------------------------------------------
    // Save (accept role) is connected to accept() in the .ui: replace that connection so the
    // breakpoints are checked first. uic connects with the string-based syntax, so it must be
    // disconnected with the same syntax. Cancel (reject role) stays connected to reject().
    QObject::disconnect( ui.buttonBox, SIGNAL( accepted() ), &dialog, SLOT( accept() ) );
    QObject::connect( ui.buttonBox, &QDialogButtonBox::accepted, &dialog, [&dialog, &breakpoints]() {
        if ( !AreValidBreakpoints( BreakpointsFromTable( breakpoints ) ) )
        {
            QMessageBox::warning( &dialog, dialog.windowTitle(), QObject::tr( "The colour scale needs at least 2 breakpoints, and the first and last values must differ." ) );
            return;
        }
        dialog.accept();
    } );

    // Restore Defaults has the reset role: the button box only reports it through clicked()
    QObject::connect( ui.buttonBox, &QDialogButtonBox::clicked, &dialog, [&dialog, &ui, &breakpoints, updateButtons]( QAbstractButton* button ) {
        if ( ui.buttonBox->buttonRole( button ) != QDialogButtonBox::ResetRole )
        {
            return;
        }
        ResetSettings();
        const PluginSettings defaults = DefaultSettings();
        ShowSettings( ui, breakpoints, defaults );
        updateButtons();
        RegisterScoreColorScale( defaults.scoreBreakpoints );
        ccLog::Print( QString( "[GUGIK] Settings restored to defaults" ) );
        QMessageBox::information( &dialog, dialog.windowTitle(), QObject::tr( "The settings have been restored to their default values." ) );
    } );

    if ( dialog.exec() != QDialog::Accepted )
    {
        return;
    }

    const PluginSettings settings = SettingsFromDialog( ui, breakpoints );
    SaveSettings( settings );
    RegisterScoreColorScale( settings.scoreBreakpoints );
    ccLog::Print( QString( "[GUGIK] Settings saved: parallel processing %1 (%2 processes), score colour scale with %3 breakpoints (%4 .. %5), "
                           "limited column set %6, check ZIP files %7, confirm loading by selection above %8 tiles. "
                           "They apply to the next build, conversion, Open workspace or selection." )
                      .arg( YesNo( settings.parallelProcessing ) )
                      .arg( settings.processCount )
                      .arg( settings.scoreBreakpoints.size() )
                      .arg( settings.scoreBreakpoints.front().value )
                      .arg( settings.scoreBreakpoints.back().value )
                      .arg( YesNo( settings.limitedColumns ), YesNo( settings.checkZipExists ) )
                      .arg( settings.confirmLoadThreshold ) );
}

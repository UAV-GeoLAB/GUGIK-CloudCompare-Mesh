#include "qGugikMesh.h"

#include "PluginSettings.h"
#include "ScoreColorScale.h"

#include "tools/BuildFastPreviews.h"
#include "tools/OpenWorkspace.h"
#include "tools/SettingsDialog.h"
#include "workspace/Workspace.h"

// CCPluginAPI
#include <ccMainAppInterface.h>


// qCC_db
#include <ccGenericMesh.h>
#include <ccHObjectCaster.h>

#include <QAction>
#include <QMainWindow>
#include <QMenu>


qGugikMesh::qGugikMesh( QObject* parent )
	: QObject( parent )
	// Qt resource path of info.json (prefix from qGugikMesh.qrc)
	, ccStdPluginInterface( ":/CC/plugin/qGugikMesh/info.json" )
{
}

qGugikMesh::~qGugikMesh()
{
	// The workspace doesn't touch the DB tree here: at shutdown it may already be gone
	m_workspace.reset();
}

void qGugikMesh::setMainAppInterface( ccMainAppInterface* app )
{
	ccStdPluginInterface::setMainAppInterface( app );

	// CloudCompare doesn't store locked colour scales: add "GUGiK Score (absolute)" at each start
	gugik::RegisterScoreColorScale( gugik::LoadSettings().scoreBreakpoints );
}

QList<QAction*> qGugikMesh::getActions()
{
	if ( pluginMenu == nullptr )
	{
		QWidget* parentWidget = ( m_app != nullptr ) ? m_app->getMainWindow() : nullptr;

		pluginMenu = new QMenu( getName(), parentWidget );
		pluginMenu->setIcon( getIcon() );
		pluginMenu->menuAction()->setToolTip( getDescription() );

		QAction* buildFastPreviewsAction = pluginMenu->addAction( tr("Build fast mesh previews"));
		buildFastPreviewsAction->setToolTip( tr( "Build BIN format mesh files for fast reading" ) );
		connect( buildFastPreviewsAction, &QAction::triggered, this, &qGugikMesh::BuildFastPreviews );

		QAction* openWorkspaceAction = pluginMenu->addAction( tr("Open workspace"));
		openWorkspaceAction->setToolTip( tr("Open workspace folder to load index and use fast previews") );
		connect(openWorkspaceAction, &QAction::triggered, this, &qGugikMesh::OpenWorkspace);

		QAction* settingsAction = pluginMenu->addAction( tr( "Settings" ) );
		settingsAction->setToolTip( tr( "Settings of the GUGIK mesh tools" ) );
		connect( settingsAction, &QAction::triggered, this, &qGugikMesh::EditSettings );

		// QAction* aboutAction = pluginMenu->addAction( tr("About"));
	}

	return { pluginMenu->menuAction() };
}

void qGugikMesh::BuildFastPreviews() {
	if (m_app == nullptr) {
		return;
	}

	gugik::BuildFastPreviews( m_app );
}

void qGugikMesh::OpenWorkspace() {
	if (m_app == nullptr) {
		return;
	}

	gugik::OpenWorkspace(m_app, m_workspace);
	connectWorkspace();
}

void qGugikMesh::connectWorkspace()
{
	if ( m_workspace )
	{
		// Queued: the slot replaces the workspace, whose panel holds the combo box that emitted.
		// Unique: a workspace kept after a failed switch is already connected.
		connect( m_workspace.get(), &gugik::Workspace::csvChangeRequested, this, &qGugikMesh::onWorkspaceCsvChangeRequested,
		         static_cast<Qt::ConnectionType>( Qt::QueuedConnection | Qt::UniqueConnection ) );
	}
}

void qGugikMesh::onWorkspaceCsvChangeRequested( const QString& workspacePath, const QString& csvName )
{
	if ( m_app == nullptr )
	{
		return;
	}

	if ( !gugik::LoadWorkspace( m_app, m_workspace, workspacePath, csvName ) && m_workspace )
	{
		// refused before the current workspace was touched: show its CSV in the combo box again
		m_workspace->showActiveCsv();
	}
	connectWorkspace();
}

void qGugikMesh::EditSettings()
{
	gugik::EditSettings( ( m_app != nullptr ) ? m_app->getMainWindow() : nullptr );
}
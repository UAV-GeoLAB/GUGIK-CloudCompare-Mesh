#pragma once

#include "ccStdPluginInterface.h"

#include <memory>

namespace gugik
{
	class Workspace;
}

class qGugikMesh : public QObject, public ccStdPluginInterface
{
	Q_OBJECT
	Q_INTERFACES( ccPluginInterface ccStdPluginInterface )
	Q_PLUGIN_METADATA( IID "gugik.cloudcompare.plugin.qGugikMesh" FILE "../info.json" )

public:
	explicit qGugikMesh( QObject* parent = nullptr );
	~qGugikMesh() override;

	// ccStdPluginInterface
	QList<QAction*> getActions() override;
	//! Called by CloudCompare when it loads the plugin: also registers the plugin's colour scale
	void setMainAppInterface( ccMainAppInterface* app ) override;

private:
	void BuildFastPreviews();
	void OpenWorkspace();
	void EditSettings();
	//! Connects the current workspace (if any) to onWorkspaceCsvChangeRequested
	void connectWorkspace();
	//! "Active ranking" changed in the workspace's panel: loads the workspace again from that CSV
	void onWorkspaceCsvChangeRequested( const QString& workspacePath, const QString& csvName );

	QMenu* pluginMenu = nullptr;
	std::unique_ptr<gugik::Workspace> m_workspace; //!< created by Open workspace
	// QAction* aboutAction = nullptr;
};

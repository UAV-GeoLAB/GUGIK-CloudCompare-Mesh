#pragma once

class QWidget;

namespace gugik
{
    //! Plugins > GUGIK mesh > Settings (layout: ui/settings.ui)
    /** - Save: stores the settings (they apply to the next build / conversion / Open workspace)
        - Cancel: closes without changing them
        - Restore Defaults: removes the saved settings right away (qGugikMesh/Settings, also
          "Do not ask again" before converting) and shows the default values; the dialog stays open
    **/
    void EditSettings( QWidget* parent );
}

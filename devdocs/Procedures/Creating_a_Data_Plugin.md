Creating a Data Plugin {#creating_a_data_plugin}
===================================================

# Purpose
This procedure describes how to build a Data Importer or Data Exporter plugin for PGSuper/PGSplice,
using the `IEPluginExample` project (`PGSuper\IEPluginExample`) as a worked example. Unlike a
Project Importer (see \ref creating_a_project_importer "Creating a Project Importer"), a data
plugin is a simple, on-demand operation against the *currently open* project - it does not
participate in document creation. See \ref extensibility "Extensibility" for how these roles
compare to the others.

# The interfaces
Both roles are plain C++ abstract classes declared in `namespace PGS` in
`Include\Plugins\PGSuperIEPlugin.h`:
~~~
namespace PGS
{
   class IDataImporter { ... };   // imports into the current project
   class IDataExporter { ... };   // exports from the current project
};
~~~
A single DLL can implement both roles - `IEPluginExample.dll` implements both, alongside its
Project Importers. Each concrete class derives from `WBFL::EAF::ComponentObject` (the base for every
component in this component model) and from the role interface itself:
~~~
class CPGSuperDataImporter : public WBFL::EAF::ComponentObject,
                              public PGS::IDataImporter
{ ... };
~~~
`IDataImporter::Import` and `IDataExporter::Export` read or write the *currently open* project - the
example importer changes the roadway alignment (`PGSuperDataImporter.cpp`), and the example exporter
writes pier and girder data to a text file (`PGSuperDataExporter.cpp`). Both receive a
`std::shared_ptr<WBFL::EAF::Broker>`, which is how they reach the host application's agents (the
interfaces under `Include\IFace`) to read or write project data - the broker handed to them is
always for a project the user already has open and fully loaded, so unlike a Project Importer there
is no document-creation sequence to understand first.

# Errors, Cancel and changes {#error_handling_in_a_plug_in}
These rules are for data plugins and project importers.

`Init`, `Import` and `Export` return nothing. They have done their work, or they throw. There are no
`HRESULT`s.

What happened | What the plugin does | What the program does
---|---|---
The user pressed Cancel | Returns without doing anything | Nothing. Cancel isn't an error
The plugin can't do its work, such as when a file can't be written | Throws `PGS::XUnwind` with a message for the user | Shows the message, writes it to the log with the name of the plugin, and carries on
The project refuses the imported data | Nothing. `PGS::XInput` comes from the project | As above. The project is as it was
`Init` fails | Throws | Leaves the plugin out of the menu and tells the user. The other plugins work
An error that nobody planned for, such as `std::out_of_range` | Nothing | Says which plugin failed, offers to save, and closes

~~~
#include <psgLib/PGSExceptions.h>

void CPGSuperDataExporter::Export(std::shared_ptr<WBFL::EAF::Broker> pBroker)
{
   CFileDialog dialog(FALSE, _T("txt"));
   if (dialog.DoModal() != IDOK) return; // Cancel

   std::ofstream file(dialog.GetPathName());
   ...
   file.close();
   if (!file) PGS_THROW_UNWIND(ExportFailed, std::format(_T("The data wasn't exported. {} can't be written."), dialog.GetPathName().GetString()));
}
~~~

- **Don't show the message of an error yourself.** The user would see it twice.
- **Don't catch what you don't expect.** A calculation can throw `PGS::XUnwind`, for example when live
  load distribution factors can't be computed. Let it go on. Its message says what is wrong with the
  bridge.
- **Check the file after it is closed.** A full disk isn't noticed before that.

**An importer changes the project in one edit.** The import is then one step in the Undo list, and if
something fails nothing is changed:
~~~
GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);
auto edit = pProjectEdit->Edit(_T("Import alignment"));
pRoadway->SetAlignmentData2(alignment);
pRoadway->SetProfileData2(profile);
edit.Commit(); // without this, everything is put back
~~~
Ask the user everything before the edit begins, and say that the import worked after `Commit`, which
can refuse it. If the next step needs results that are calculated from the step before it, such as the
bridge that is placed on an imported alignment, call `IProjectEdit::UpdateAgents` between them. Don't
use `IEvents::HoldEvents`: if the import fails, the changes made so far stay.

# Registering a new data plugin

## 1. Pick your CLSID and CATID
Each concrete class needs its own CLSID (use GUIDGEN, don't reuse the example's). The CATID
identifies which role the class plays:
~~~
CATID_PGSuperDataImporter / CATID_PGSpliceDataImporter
CATID_PGSuperDataExporter / CATID_PGSpliceDataExporter
~~~
(all declared in `PGSuperIEPlugin.h`).

## 2. Add your class to the DLL's object map
`IEPluginExample.cpp` builds a `WBFL::EAF::ComponentModule` and a CLSID -> C++ class map:
~~~
WBFL::EAF::ComponentModule _Module;
EAF_BEGIN_OBJECT_MAP(ObjectMap)
   EAF_OBJECT_ENTRY(CLSID_PGSuperDataImporter, CPGSuperDataImporter)
   EAF_OBJECT_ENTRY(CLSID_PGSuperDataExporter, CPGSuperDataExporter)
EAF_END_OBJECT_MAP()
~~~
`CIEPluginExampleApp::InitInstance()` calls `_Module.Init(ObjectMap)`. This is not classic COM
self-registration (there's no `.idl`/`.rgs` in the project, and no `DllGetClassObject`) - it's a
lightweight in-DLL factory that the framework calls through `boost::dll`
(see `Include\EAF\ComponentModule.h`).

## 3. Register the component in a manifest
Instead of the Windows registry, components are registered in a JSON manifest file next to your
DLL - see \ref component_manifests "Component Manifests" for the full explanation, including how to
build one and how it's discovered at startup.

## 4. Confirm the host can find it
At startup, the host application enumerates all registered components under a given CATID and
instantiates each one on demand. For Data Importers/Exporters this happens in
`PGSuperAppPlugin\PGSuperPluginMgr.h` (`GetImporterCATID()`/`GetExporterCATID()`). The **Manage
Plugins and Extensions** dialog (`PGSuperAppPlugin\PGSuperPluginApp.cpp`) lets the user see and
enable/disable everything registered under `CATID_PGSuperDataImporter`,
`CATID_PGSuperDataExporter`, and `CATID_PGSuperExtensionAgent`.

# Optional: integrating your own help content
A data plugin can additionally implement `PGS::IPluginDocumentation` (also in `PGSuperIEPlugin.h`)
to hook its own documentation into the host's help system - `IEPluginExample` does not implement
this, but the interface exists for plugins that ship their own help content. `LoadDocumentationMap`
returns `false` if the map can't be read. The plugin still works, but without its help.

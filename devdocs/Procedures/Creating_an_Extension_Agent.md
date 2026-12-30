Creating an Extension Agent {#creating_an_extension_agent}
============================================================

# Purpose
This procedure describes how to build an Extension Agent for PGSuper/PGSplice, using the
`ExtensionAgentExample` project (`PGSuper\ExtensionAgentExample`) as a worked example. An Extension
Agent is an optional agent in the \ref architecture "Agent/Broker architecture" - it has the same
base as a required core agent, but is loaded on demand and typically integrates with the UI,
reporting, and graphing subsystems. Additionally an Extension Agent can perform engineering calculations to extend the functional capabilities of the program. See
\ref extensibility "Extensibility" for how this compares to a Project Importer, Data Importer, or
Data Exporter, and \ref adding_an_interface_to_an_agent for the general mechanics of adding a
broker-registered interface to any agent.

# The agent class
Every agent - core or extension - derives from `WBFL::EAF::Agent` (`Include\EAF\Agent.h`) and
overrides `GetName()`, `RegisterInterfaces()`, `Init()`, `Reset()`, `ShutDown()`, and `GetCLSID()`.
What makes an agent an *extension* agent is not a special interface, but (a) its CATID
registration (see Registration below) and (b) which optional "integration" mixins it implements.
`CExampleExtensionAgent` (`ExampleExtensionAgent.h`) implements all four:

~~~
class CExampleExtensionAgent : public CCmdTarget, // must be listed first - see Warning C4407
   public WBFL::EAF::Agent,
   public WBFL::EAF::IAgentPersist,             // persist data into the project file
   public WBFL::EAF::IAgentUIIntegration,       // add menus/toolbars/views/tabs
   public WBFL::EAF::IAgentReportingIntegration,// add or modify reports
   public WBFL::EAF::IAgentGraphingIntegration, // add graphs
   public IEditBridgeCallback, public IEditPierCallback, /* ...one per dialog it extends... */
   public IExtendUIEventSink,
   public WBFL::EAF::ICommandCallback
{ ... };
~~~
`CCmdTarget` must come first in the inheritance list (see the warning comment in the header itself)
because of how MFC message-map dispatch resolves the vtable.

# Capabilities

## Property-page tabs
Declared in `Include\IFace\ExtendUI.h`. For each dialog you want to extend there's an
`IEditXxxCallback` interface (e.g. `IEditPierCallback`, `IEditGirderCallback`) with a
`CreatePropertyPage(...)` and an `OnOK(...)` method, plus PGSuper-only and PGSplice-only
registration hubs, `IExtendPGSuperUI`/`IExtendPGSpliceUI` (both extend the common `IExtendUI`).
Register your callback in `RegisterInterfaces()`/an equivalent setup method:
~~~
GET_IFACE(IExtendPGSuperUI, pExtendPGSuperUI);
pExtendPGSuperUI->RegisterEditPierCallback(this, nullptr);
~~~
(`ExampleExtensionAgent.cpp`, `RegisterUIExtensions()`). Every `IEditXxxCallback` also derives from
`IExtensionPageCallback`, whose `GetPropertyPagePosition()` lets you say where your tab goes
(`AtStart()`/`AtEnd()`/`Before(name)`/`After(name)`/`AtIndex(n)`) - the default is `AtEnd()`, so
existing extension agents that don't override it keep today's append-only behavior.
`ExtensionAgentExample` demonstrates two shapes of page: `CEditPierPage` (`EditPierPage.h`) reads
live data through the `IEditPierData*` its constructor is given, while `CExtensionPage`
(`ExtensionPage.h`) is a deliberately simpler, self-contained page used by every other callback.

### Naming your tab, and opening a dialog straight to it
`IExtensionPageCallback` also has `GetPropertyPageName()`, which lets your page be found by name
later - e.g. by a menu command you add that should open the host dialog directly to your tab,
rather than to whatever tab the dialog opens on by default. It's not pure virtual; the default
returns an empty string, in which case the framework falls back to an internal auto-generated name
(`"ExtensionN"`) that isn't predictable from outside, so override it whenever you need to address
your own page:
~~~
std::_tstring GetPropertyPageName() override { return _T("Georeferencing"); }
~~~
(`PGSuperIfcExtensions\IfcExtensionAgent.h` - the real example this pattern was built for: it adds
its own "Georeferencing" tab to the Alignment dialog via `AtStart()`, then adds an **Edit >
Georeferencing...** menu command that jumps straight to it.)

Every `IEditByUI::EditXxxDescription(...)` method that opens a tabbed dialog (`EditAlignmentDescription`,
`EditBridgeDescription`, `EditPierDescription`, `EditSpanDescription`, `EditGirderDescription`,
`EditSegmentDescription`, `EditTemporarySupportDescription`, `EditClosureJointDescription`) takes the
target page as an `LPCTSTR pageName`, not a numeric index - tab *position* is no longer a reliable
way to identify a tab, because your extension page (or another extension's) can be inserted before
or between the built-in ones via `ExtensionPagePosition`. Built-in page names are the
`XXXDLG_PAGE_*` constants next to `ExtensionPagePosition` in `Include\IFace\ExtendUI.h` (e.g.
`ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT`, `BRIDGEDLG_PAGE_FRAMING`, `PIERDLG_PAGE_CONNECTIONS`) -
use the same constants with `ExtensionPagePosition::Before()`/`After()` to position your tab
relative to a specific built-in one. To open a dialog directly to your own tab, call the matching
`IEditByUI` method with the name you returned from `GetPropertyPageName()`:
~~~
GET_IFACE(IEditByUI, pEditByUI);
pEditByUI->EditAlignmentDescription(_T("Georeferencing"));
~~~
If the name doesn't match any page currently in the dialog (e.g. a stale name, or the callback
wasn't registered), the dialog just opens on its normal default tab instead of failing.

### A known limitation: transaction execution order doesn't follow tab order
When such a dialog closes with OK, the transaction representing "what you edited" is built by
`OnOK(...)` returning a `WBFL::EAF::Transaction` (or `nullptr` for no undo/redo support - don't
return `nullptr` unless your page genuinely has nothing to undo). The host merges that with its own
built-in-tabs transaction into a macro transaction - but **always** in the same fixed order (the
built-in edit first, then every extension's edit in callback-registration order), regardless of
where your tab actually sits among the built-in ones. An extension page positioned with `AtStart()`
still has its edit undo/redo *after* the built-in tabs' edit, not before, and two extensions on the
same dialog undo/redo in registration order, not left-to-right tab order. See the longer comment
next to `IExtensionPageCallback` in `Include\IFace\ExtendUI.h` for the full explanation and why it
hasn't been fixed yet (it would require splitting each dialog's built-in-tabs transaction into one
piece per page).

## Menu and toolbar commands
`Include\EAF\EAFUIIntegration.h` declares `IEAFMainMenu` (get the main menu / build a context menu)
and `IEAFToolbars` (create/get/destroy a toolbar). Commands you add are routed back to your agent
through `WBFL::EAF::ICommandCallback::OnCommandMessage`, handled with an ordinary MFC message map:
~~~
GET_IFACE(IEAFMainMenu, pMainMenu);
m_MyMenu = pMainMenu->GetMainMenu()->CreatePopupMenu(...);
...
BEGIN_MESSAGE_MAP(CExampleExtensionAgent, CCmdTarget)
   ON_COMMAND(ID_COMMAND1, &CExampleExtensionAgent::OnCommand1)
END_MESSAGE_MAP()
~~~
(`ExampleExtensionAgent::CreateMenus()`/`CreateToolBar()`). This example only shows adding a new
top-level menu and a new toolbar - for splicing commands into an *existing* menu, adding buttons to
an existing toolbar, accelerator keys, and the full API, see
\ref WBFL_EAF_UIIntegration "UI Integration" in the WBFL EAF devdocs.

## Views
`IEAFViewRegistrar::RegisterView` registers a `CView`/`CFrameWnd` pair the same way PGSuper's own
report and graph views are registered. `ExampleExtensionAgent::RegisterViews()` registers `CMyView`
(`MyView.h`), which holds a `std::shared_ptr<ICommandCallback>` back to the agent for routing its
own commands. See \ref WBFL_EAF_UIIntegration "UI Integration" in the WBFL EAF devdocs for the full
`IEAFViewRegistrar` API and the related `IEAFViewController`.

## Reports

### Adding a new report
`Include\EAF\EAFReportManager.h`'s `IEAFReportManager::AddReportBuilder` registers a brand new
report. `ExampleExtensionAgent::RegisterReports()` builds a
`WBFL::ReportMgr::ReportBuilder("Extension Agent Report")` with a `CMyReportSpecificationBuilder`
(`MyReportSpecificationBuilder.h`) and a `CMyChapterBuilder` (`MyChapterBuilder.h`).

`CMyReportSpecificationBuilder` is the piece that actually decides what your report reports on. It
implements two methods: `CreateReportSpec`, which shows UI (here just an `AfxQuestion` prompt) and
builds a `CMyReportSpecification`, and `CreateDefaultReportSpec`, which is called instead when the
user picks your report from the "quick report" menu and must not show UI - `CMyReportSpecification`
has no notion of a sensible default, so it just delegates back to `CreateReportSpec`. See
\ref WBFL_Reporting_Specifications "Report Specifications" for the full contract, a line-by-line
walkthrough of this exact example, and a contrasting example that *does* have a usable default. See
\ref WBFL_EAF_Reporting_QuickReports "Quick Reports" for how these two methods surface in the
application's menus, toolbar button, and view context menus.

### Modifying an existing report
To add or remove a chapter on a report *another* agent defined - rather than building your own -
look the report up by name with `IEAFReportManager::GetReportBuilder`, then call
`WBFL::ReportMgr::ReportBuilder::InsertChapterBuilder`/`RemoveChapterBuilder` on the result:
~~~
GET_IFACE(IEAFReportManager, pReportMgr);
auto pReportBuilder = pReportMgr->GetReportBuilder(_T("Some Existing Report"));
pReportBuilder->InsertChapterBuilder(std::make_shared<CMyChapterBuilder>(), _T("SomeExistingChapterKey"));
~~~
`ExtensionAgentExample` doesn't exercise this path - it only adds chapters to its own brand-new
report via `AddChapterBuilder` - but the API is there for extending someone else's report.

See \ref WBFL_EAF_Reporting "Reporting" in the WBFL EAF devdocs for the full `IEAFReportManager` API,
including `ReportBuilder::Hidden()` versus `RemoveReportBuilder` for hiding a report without fully
unregistering it.

## Graphs
`Include\EAF\EAFGraphManager.h`'s `IEAFGraphManager::AddGraphBuilder` registers a brand new graph.
`ExampleExtensionAgent::RegisterGraphs()` adds three `CTestGraphBuilder*` instances
(`TestGraphBuilder.h`). `AddGraphBuilder` and `AddReportBuilder` return `false` if the name is already in use, for example by
another extension. Nothing is added then. Choose another name and add it again, as the example does. See \ref WBFL_EAF_Graphing "Graphing" in the WBFL EAF devdocs for the full
`IEAFGraphManager` API.

## With and without windows
An extension can be loaded by a program that has no windows, such as a command line program or a script. `Init` is always
called. `IntegrateWithUI` is called only when there are windows:

Where | What belongs there
------|-------------------
`Init` | Your data (`JoinEdits`), and events about the project
`IntegrateWithUI(true)` | Menus, toolbars, views, bitmaps, pages in dialogs, `IExtendUIEventSink`
`IntegrateWithReporting(true)` | Reports. They are also made without windows

- Interfaces for windows, such as `IEAFMainMenu` and `IExtendPGSuperUI`, don't exist without them. Don't ask for them in `Init`.
- Don't show a message box or a dialog while your data is loaded, checked or calculated. Report the problem from `Validate`,
  or throw.

## Telling the user about a problem
Post an item to the Status Center when there is a problem with the input, or when a result can't be calculated. An item is data: a severity, a rule, a message, where the input is, and the changes that solve the problem. A script and an MCP server can read it too, so an item has no window of its own. @ref WBFL_EAF_StatusCenter tells how.

Remove your items when the problem is gone, usually by removing all of them before the input is checked again.

## Data of your own
An extension that adds data to the project keeps it in a class derived from `WBFL::EAF::EditableInput`,
and joins the edits of the project. `ExampleInput.h` has the whole class of the example:
~~~
class CExampleInput : public WBFL::EAF::EditableInput
{
public:
   WBFL::EAF::EditPart<ExampleData> Data{ *this };

protected:
   void Validate(WBFL::System::ValidationReport& report) const override
   {
      if (Data->Answer.empty()) report.AddError(_T("Example.Answer"), _T("Enter some text."));
   }
};
~~~
The agent joins in `Init`, and leaves in `IntegrateWithUI(false)`:
~~~
GET_IFACE(IEAFTransactions,pTransactions);
pTransactions->JoinEdits(m_Input);    // Init

pTransactions->LeaveEdits(m_Input);   // IntegrateWithUI(false): clears the Undo list, which has your data
~~~
From then on:
- **An edit is all or nothing.** If the change of the bridge or the change of your data fails, both are put back.
- **Your rules are checked** when an edit that changes your data is committed. An edit that adds an error is refused,
  and nothing changes.
- **Undo and Redo put back your data too**, in the same step as the bridge.
- **The Status Center lists your problems**, errors and warnings, when the project is opened and after every edit, Undo and Redo.
  `IEAFValidation::Validate` returns the same list, with those of the other extensions, for commands and scripts. Say in the
  message what the problem is about: the list has the problems of everyone.

There are two ways to make a change:

What | How | In the example
-----|-----|---------------
A page in one of PGSuper's dialogs | `OnOK(...)` returns `m_Input.Data.CreateTransaction(name, newValue)`. There is no transaction class to write. | `OnOK(CPropertyPage*,IEditPierData*)`
Your own command or dialog | Open an `EditScope`, change the data and commit. There is no transaction class. | `SimulateUserInput`

Rules to follow:
- **Don't change the data in `OnOK`.** It is called before the edit starts, so a failed edit wouldn't put the data back.
- **Return `nullptr` from `OnOK` if the page wasn't changed.** Your data then isn't part of the edit.
  `CreateTransaction` does this for you, if your data has an `operator==`.
- **Give the transaction values, not the page.** It is executed after the dialog has closed, and again for Redo. If a page
  changes several `EditPart`s, put their transactions in a `WBFL::EAF::MacroTxn` and return that. Leave out the ones that
  are `nullptr`.
- **An extension can't refuse a change to the bridge.** Your rules aren't checked in an edit that changes only the
  bridge. If the new bridge makes your data wrong, `Validate` reports it, and the Status Center lists it. Don't give
  results until it is corrected.
- **Don't start an edit in an event handler** when PGSuper tells you that the bridge changed. In the handler, clear the
  results you calculated.
- **Results aren't data.** Undo puts back everything that is in an `EditPart`. If you keep results there, clear them in
  `FireHeldEvents`.

See "Changing state" in \ref WBFL_Error_Handling "Error Handling" for edit scopes.

## Persisting data
Implement `IAgentPersist::Load`/`Save` (`Include\EAF\Agent.h`) using the native
`WBFL::System::IStructuredLoad`/`IStructuredSave` interfaces:
~~~
WBFL::EAF::Broker::LoadResult CExampleExtensionAgent::Load(WBFL::System::IStructuredLoad* pStrLoad)
{
   if (!pStrLoad->BeginUnit(_T("ExampleExtensionAgent")))
      return WBFL::EAF::Broker::LoadResult::Error;

   std::_tstring answer;
   if (!pStrLoad->Property(_T("SampleData"), &answer))
      return WBFL::EAF::Broker::LoadResult::Error;

   // Load() isn't an edit: a file with a problem must open, so nothing is checked and there is no Undo step
   ExampleData data;
   data.Answer = answer;
   m_Input.Data.Load(data);

   if (!pStrLoad->EndUnit())
      return WBFL::EAF::Broker::LoadResult::Error;

   return WBFL::EAF::Broker::LoadResult::Success;
}

bool CExampleExtensionAgent::Save(WBFL::System::IStructuredSave* pStrSave)
{
   pStrSave->BeginUnit(_T("ExampleExtensionAgent"), 1.0);
   pStrSave->Property(_T("SampleData"), m_Input.Data->Answer.c_str());
   pStrSave->EndUnit();
   return true;
}
~~~
(`ExampleExtensionAgent.cpp`). Each agent's data is wrapped by the broker in its own `"Agent"` unit
tagged with the agent's CLSID (`Broker::SaveAgentData`, `WBFL\EAF\Broker.cpp`) - this is what makes
the "data is retained when opened without the extension agent installed" guarantee work, by
capturing and replaying the raw unit of any agent that isn't currently loaded. See
\ref WBFL_EAF_DataPersistence "Data Persistence" in the WBFL EAF devdocs for the full
`IStructuredLoad`/`IStructuredSave` API and exactly how that passthrough works.

## Documentation and Help
An extension agent can integrate its own help content with PGSuper/PGSplice's documentation system
by implementing `WBFL::EAF::IAgentDocumentationIntegration` (`Include\EAF\Agent.h`) - see
\ref WBFL_EAF_Documentation "Documentation and Help" in the WBFL EAF devdocs for the interface, the
`.dm` doc-map file format, and the `PluginAppDocumentationImpl` helper. This is a different interface
from `PGS::IPluginDocumentation` (`Include\Plugins\PGSuperIEPlugin.h`), which is the equivalent for
Project Importer/Data Importer/Data Exporter plug-ins rather than Extension Agents.

## Command Line Processing
An extension agent - like any agent - can handle its own command-line switches by implementing
`WBFL::EAF::IEAFProcessCommandLine` (`Include\EAF\EAFUIIntegration.h`). See
\ref WBFL_EAF_CommandLine "Command Line Processing" in the WBFL EAF devdocs for the interface and
how it's discovered (a plain RTTI probe over every loaded agent, not a broker interface lookup, so
it's available to core agents and extension agents alike).

# Registration
Extension agents use the same manifest mechanism as importers/exporters - see
\ref component_manifests "Component Manifests" for the full explanation of what a manifest is, how
to build your own, and how it's discovered at startup - but register under a different CATID pair,
declared in `Include\PGSuperCatCom.h` / `Include\PGSpliceCatCom.h`:
~~~
CATID_PGSuperExtensionAgent
CATID_PGSpliceExtensionAgent
~~~
`ExtensionAgentExample` itself is registered under *both* categories at once in
`DoNotDistribute_Examples.Manifest.PGSuper` (shown in full in \ref component_manifests "Component Manifests"),
since the same DLL supports both PGSuper and PGSplice:
~~~
WBFL::EAF::ComponentManager::GetInstance().RegisterComponent(
   _T("Example Extension Agent"), CLSID_ExampleExtensionAgent,
   _T("ExtensionAgentExample.dll"),
   { CATID_PGSuperExtensionAgent, CATID_PGSpliceExtensionAgent });
~~~
At startup, `CEAFBrokerDocument::LoadAgents()` (`WBFL\EAF\EAFBrokerDocument.cpp`) loads required
agents first, then calls `Broker::LoadExtensionAgents(GetExtensionAgentCategoryID())` - unlike
required agents, a failure to load an extension agent doesn't stop the application, it just prompts
to disable that agent. Users can enable/disable installed extension agents from the **Manage
Plugins and Extensions** dialog (`PGSuperAppPlugin\PGSuperPluginApp.cpp`).

# Step-by-step
-# Pick a CLSID for your agent class (GUIDGEN - don't reuse the example's).
-# Derive your agent class from `WBFL::EAF::Agent` plus whichever `IAgentXxxIntegration` mixins you
   need, and whichever `IEditXxxCallback`/other interfaces you need, following
   `CExampleExtensionAgent`'s shape.
-# Implement `GetName()`, `RegisterInterfaces()`, `Init()`, `Reset()`, `ShutDown()`, `GetCLSID()`,
   plus whichever integration methods (`IntegrateWithUI`, `IntegrateWithReporting`,
   `IntegrateWithGraphing`) and `Load`/`Save` you need.
-# Add your class to your DLL's `EAF_BEGIN_OBJECT_MAP`/`EAF_OBJECT_ENTRY`/`EAF_END_OBJECT_MAP` (see
   `ExtensionAgentExample\dllmain.cpp`).
-# Register your CLSID under `CATID_PGSuperExtensionAgent` and/or `CATID_PGSpliceExtensionAgent` in
   a manifest, following the `PGSuper_Examples()` pattern above.
-# Build, install the manifest and DLL alongside the application, and enable your agent from the
   Manage Plugins and Extensions dialog.

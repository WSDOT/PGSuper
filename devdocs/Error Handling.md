Error Handling {#error_handling}
================================
> **Status (December 2026): decided, and being implemented.** This page describes how PGSuper and PGSplice will handle errors. The names marked *(planned)* don't exist yet. The exceptions do, but most of the code doesn't use them yet. "Today and after the change" says what the program does until then.

This page covers what PGSuper and PGSplice add to WBFL's page "Error Handling", which has the general rules and tools. @ref handling_of_input_errors explains how input problems are presented to the user, and @ref logging describes the log. "PGSuper" on this page means both programs.

# What can go wrong
Everything PGSuper does is either a change to the input or a request for a result. Four things can happen when it doesn't work:

What happened | Example | What PGSuper does | Is the project changed?
---|---|---|---
**Bad input** | A span length of -10 ft | Refuses the change and says why | No
**A problem in the input** | An 85 degree skew | Keeps the change and lists the problem in the Status Center | Yes, as requested
**A calculation can't be done** | The span is less than twice the girder spacing, so the effective flange width equation doesn't apply | Stops that request, says why, and carries on | No
**An unexpected error** | A mistake in the program | Puts the change back and carries on, if it happened inside a change. Otherwise writes it to the log, offers to save in a recovery file, and closes | No, but outside a change the program can't be sure

The same rules apply to the windows, the command line, scripts, plug-ins and servers. Only the way the message arrives is different:

&nbsp; | Bad input | A calculation can't be done | An unexpected error
---|---|---|---
**Window** | A message at the field. The dialog stays open | A message, or the text in the report or graph window | A message with the location of the log. If the change couldn't be put back, or the error wasn't in a change: an offer to save in a recovery file, then the program closes
**Command line** | The problem in the `.err` file, exit code 4 | The same | The `.err` file and the log, exit code 2
**Script** *(planned)* | `InputError` | `RequestFailed` | `ProgrammingError`; `FatalError` if the project can't be used any more
**Server (MCP)** *(planned)* | An error result with the reason, the field and the value | An error result with the reason | An error result, `InternalError`

A command line, script or server never waits for someone to press OK. "The command-line host's boundary" in WBFL's page has all exit codes.

# Bad input
## One place decides
The ProjectAgent holds the input, and it is the only place that accepts or refuses a change. Dialogs, scripts, importers, extension agents and TOGA all change the project through its interfaces, so all of them get the same checks.

## Three cases
Case | Examples | When | Result
---|---|---|---
**1. The value is wrong on its own** | A negative span length. A project criteria name that isn't in the library. A strand count of -2 | At once | Refused with `PGS::XInput`. Nothing changes
**2. The bridge can't be built from it** | Pier 2 is before pier 1. A girder orientation the girder type doesn't have. A segment without a length | When the edit is complete | The whole edit is refused with `PGS::XInput`, and everything is put back
**3. The bridge can be built, but something is wrong or unusual** | An 85 degree skew. L/S less than 2 | After the edit | Kept. The Status Center lists it

The difference between cases 2 and 3 is whether there is a bridge to draw and analyze. Because of case 2, the bridge can always be built after an edit, so the views, AutoCalc and the exporters don't have to check it.

A problem in case 3 may still prevent a calculation. See "When a calculation can't be done".

An index or a key that doesn't exist, such as span 12 of a 3 span bridge, isn't bad input. The calling code made a mistake, and gets `XProgrammingError` from a `PRECONDITION`. A program that takes the index from its user has to check it first.

## Changes that are only right together
Moving pier 1 past pier 2 is wrong, unless pier 2 moves too. Put changes like this in one edit. The bridge is checked once, at the end.

C++:
~~~{.cpp}
GET_IFACE2(pBroker, IProjectEdit, pProjectEdit);
auto edit = pProjectEdit->Edit(_T("Shift piers"));
pBridgeDesc->MovePier(1, 350, pgsTypes::AdjustAdjacentSpans); // past pier 2 for a moment
pBridgeDesc->MovePier(2, 450, pgsTypes::AdjustAdjacentSpans);
edit.Commit();   // checked here: kept as a whole, or put back as a whole
~~~

Script *(planned)*:
~~~{.py}
with project.edit("Shift piers"):
    project.bridge.piers[1].station = 350.0
    project.bridge.piers[2].station = 450.0
~~~

- The edit is one step in the Undo list, and the other agents are told once. See "Undo, Redo and transactions".
- If any step fails, or the script stops with an error, all of it is put back.
- Results, reports and exports can't be requested inside an edit, because the bridge may be incomplete.
- When a single change is refused because of the order of the piers, the message suggests an edit.

"Changing state" in WBFL's page has more, such as several owners of input.

## Old files
A file from an earlier version can have input that is refused today. The file opens, and the Status Center lists the errors. An edit is only refused for errors that it **adds**, so the user can correct them one at a time. A file that can't be read at all isn't opened, and the message says where the problem is.

## Checking the project
`IEAFValidation::Validate` checks the whole project and returns every problem as a `ValidationReport`. The Status Center shows the same list. Scripts use `project.validate()` *(planned)*. Problems that are only found by calculating appear when the calculation runs, and aren't in this list.

# Undo, Redo and transactions
An **edit** makes a change safe: all of it is kept, or none of it. A **transaction** is a step in the Undo list. **Every edit that is kept is a transaction.** It is made from the input as it was before and after the edit. So a change from a dialog, a script or an importer can be undone in the same way, and nobody has to write the code to undo it.

## What happens when something fails
What fails | The project | The Undo and Redo lists
---|---|---
An edit is refused, or a step of it fails | As it was before the edit | As they were. The edit isn't added, and what could be redone still can be
A transaction fails while it is executed | As it was before the transaction | As they were
Undo or Redo fails | As it was before Undo or Redo | As they were, so the user can try again
One transaction of a group fails (`MacroTxn`) | As it was before the group. The ones that were done are put back | As they were
The edit is complete, but a calculation, report or view fails afterwards | Changed, as requested. The window that failed shows the message ("Input views and output views") | The edit is in the list. The user can correct the input, or undo the edit
An unexpected error during an edit, Undo or Redo | Put back. "Unexpected errors" says when the program carries on and when it closes | As they were

In every case that is put back, the other agents aren't told of a change, because there wasn't one.

## What Undo and Redo do
- **One edit is one step,** no matter how many changes it has or which dialog pages, extensions or scripts took part. If the user changes the girder and the cross beam in one dialog, one Undo puts back both.
- **Undo puts back the input exactly as it was,** also if it had problems. An old file with an error can be corrected, and the correction can be undone. That is why Undo and Redo don't check the bridge or refuse. The Status Center is brought up to date afterwards.
- **Only input is put back.** Results are cleared and calculated again when they are needed.
- **A new edit empties the Redo list.** What was undone belongs to a project that no longer exists.
- **Undo never skips a step.** That is why there is no edit "without Undo": Undo couldn't go back past it, and all the older steps would be lost. A large import is one step like any other.
- **Library entries are input of the project.** Creating, copying, editing, renaming, deleting and importing entries are edits, whoever does it: `Library` calls the change handler that `CProjectAgentImp::Load` sets (`LibraryManager::SetChangeHandler`), and the handler runs the change in an edit. What the project changes because of the entry is in the same step. Undo puts the old values back into the same entry object, because the bridge points to it. Change an entry with the functions of `Library`, such as `UpdateEntry`, and never through a pointer to it.
- **Undo and Redo aren't possible while an edit is open.** A script that calls Undo inside an edit gets an error.
- **Opening a file starts with empty lists.** Saving doesn't change them.

## Trying a change
A trial is always put back, and leaves nothing in the lists:

~~~{.py}
with project.try_edit("Longer span") as trial:    # (planned)
    project.bridge.piers[1].station = 350.0
    for problem in trial.validate():
        print(problem.severity, problem.message)
~~~

In C++ there are two ways:

- **The project only has to be different for the function that is called.** Open an edit and don't commit it. The agents don't hear of the change, and keep the results they have. `CIgnoreRangeOfApplicability` (`PgsExt/IgnoreRangeOfApplicability.h`) does this while a maximum jacking force is computed.
- **The agents have to calculate with the other input.** Use `IProjectEdit::TryOut`. It makes the change, tells the agents, calls your function, puts everything back, and tells the agents again. All results are calculated again afterwards.

~~~{.cpp}
pProjectEdit->TryOut(
   [&] { pDescription->SetLiveLoadDistributionFactorMethod(pgsTypes::LeverRule); },
   [&] { gM = pLLDF->GetMomentDistFactor(spanKey, pgsTypes::StrengthI); });
~~~

Don't change the project with a function of an agent's interface and change it back later. Each change is an edit, so it leaves two steps in the Undo list, and if something fails in between the project stays changed.

## Transactions that are still needed
PGSuper has about 30 transaction classes today. Most of them store the old and the new data and only exist for Undo. They go away as the input they change is moved into edits. A class derived from `WBFL::EAF::Transaction` is still right for:

- plug-ins and extensions that have one now. They keep working
- a change to something that isn't project input.

`Execute` and `Undo` either do their job or throw. They return nothing. Each one runs inside an edit, so a transaction that throws leaves nothing behind, even if its own code to undo is incomplete.

~~~{.cpp}
void txnMyChange::Execute()
{
   m_pBridgeDesc->SetSpanLength(0, m_NewLength);   // throws if the length is refused
   m_pLoads->UpdatePointLoad(0, m_NewLoad);        // if this throws, the span length is put back too
}
~~~

An extension that adds a page to a dialog returns a transaction from `OnOK`. `EditPart::CreateTransaction` makes one from the new data, so the extension doesn't write a class. It becomes part of the edit of the dialog: if the extension's change fails, the bridge change is put back too.

The transaction runs after the dialog has closed, so the user would have to enter everything again if it were refused then. That is why a dialog checks the same rules before it closes (see "Dialogs"). A refusal after that is a mistake in the program, not the normal way to report bad input.

## The log
Every edit, Undo and Redo is in the log with its name, in the category `PGS.Edits`. One that was refused or put back is a warning. After a problem report, this shows what the user did.

# When a calculation can't be done
An agent that can't complete a request throws `PGS::XUnwind`. The request ends, partial results are discarded, and the project isn't changed. The user can correct the input and try again.

The Bridge agent and the Analysis agent build their models step by step. `WBFL::System::InvalidateOnException` discards a model that is half built when an exception passes, so the next request starts from the beginning and fails with the same message until the input is corrected. In the Analysis agent, `CalculateOrInvalidate` does this. The items in the Status Center stay, because they tell the user what is wrong.

Reason | Meaning | Example of the message
---|---|---
`ModelHasErrors` | The input has errors, so nothing is calculated from it | "The bridge has errors. Span 2, Girder B, Segment 1 does not have a positive length."
`Unstable` | The bridge isn't stable in one of its construction stages | "The bridge can't be analyzed because it isn't stable. Check the connections at the piers and temporary supports."
`RefinedAnalysisRequired` | The approximate methods of the specification don't apply | "The effective flange width can't be computed. The ratio of span length to girder spacing is less than 2 (LRFD 4.6.2.6.1)."
`OutsideSpecification` | A value is outside the range of an equation | "Span 1, Girder A: Prestress losses can't be computed because fpj isn't more than 0.5fpu. Increase the jacking force."
`SpecificationEdition` | The method needs another edition of the specification | "This loss method requires the 3rd Edition with 2005 interims, or later."
`ProjectCriteria` | The project criteria doesn't have a setting the calculation needs | "PGSplice requires the time-step method for prestress losses. Change it in the project criteria."
`AnalysisFailed` | The structural analysis or an iteration didn't give an answer | "The moment capacity at 45.0 ft in Span 1, Girder A didn't converge."
`ImportFailed` | Data from another program or file can't be used | "Bridge.curvel wasn't imported. The file can't be read, or it isn't a Curvel file."
`ExportFailed` | The file, or the data for another program, can't be made | "The drawing wasn't exported. C:\\Bridge.dxf can't be written."
`Cancelled` | The user pressed Cancel | No message

These replaced the `XREASON_...` values and the reasons -1 and -3. `PgsuperException.h` is gone.

## Writing the message
PGSuper writes the message, never a library. The user doesn't know that WBFL exists.

- Say what couldn't be done, where, and why. Say what to do about it if that is known.
- Name the span, girder and segment with the labels the user sees, and use the display units.
- Give the article of the specification that applies, in the numbers of the selected edition.
- Don't mention the Status Center in the message. The program adds that in a window, where there is one.

~~~{.cpp}
catch (const WBFL::LRFD::XPsLosses& e)
{
   // keep e as the cause. The log shows both
   if (e.GetReasonCode() == WBFL::LRFD::XPsLosses::Reason::fpjOutOfRange)
      PGS_THROW_UNWIND(OutsideSpecification, GetJackingStressMessage(segmentKey));
   throw; // not a problem with the input
}
~~~

`TRANSLATE_LIBRARY_ERRORS` *(planned)* does this from a table, one for each library.

## Partial results
A result that is only half calculated must not stay in a cache. `InvalidateOnException` clears the cache if the calculation doesn't complete:

~~~{.cpp}
InvalidateOnException guard([&]() noexcept { InvalidateReactions(); });
... calculate and store the reactions ...
guard.Release();   // complete, keep them
~~~

It replaces `catch (...) { Invalidate(false); throw; }`.

# Input views and output views
An edit is complete before the windows hear of it. So a window that fails doesn't undo the edit, doesn't stop the other windows from being updated, and doesn't close the program. The message is shown in the window that failed, and it goes away with the next update that works. No other window shows it.

There are two kinds of windows:

Kind | Windows | It fails because
---|---|---
**Input view** | Bridge View (plan, section, alignment and profile) and Girder View (elevation and section) | of an error in the program. Input that was accepted can always be drawn (case 2 of "Three cases"). The log says that it is a programming error, and the window asks the user to report it
**Output view** | Everything else, such as reports and graphs | the results can't be calculated with this input. That is normal: the user corrects the input

An output view is always in one of three states. Don't mix them up:

State | What the user sees
---|---
The results are up to date | The results
The results are **out of date**: AutoCalc is off, and the input was changed | The old results, in a license plate frame with "Warning: Contents out of date". Update Now calculates them
The results **can't be calculated**: the Status Center has an error, or the calculation failed | The messages of the errors and "See Status Center for Details", the same in every window (`CEAFDocument::GetInputErrorMessage`), and no results and no license plate frame

With AutoCalc on, the window is updated by itself when the user has corrected the input, for example from the Status Center. This also works for a window that was opened while there was an error: the report or graph is set up then, and calculated later.

After an unexpected error in a window, the agents discard all their results (`IProjectEdit::DiscardResults`) before the next window is updated, because a calculation that stopped half way can have left wrong ones. If that isn't possible, the program closes as described below.

**The document's proxy agent** (`CPGSuperDocProxyAgent`) only translates: events of the Agent/Broker architecture become updates in MFC's Document/View architecture. It makes no decisions about errors. The document does that (`CEAFDocument::UpdateAllViews`, `EAF/EAFViewGuard.h`).

For a new window: derive an input view from `WBFL::EAF::UI::IInputView`, and let `OnUpdate` keep and draw the message that comes with `EAF_HINT_UPDATEERROR`. `CBridgeViewPane` is an example. Reports and graphs have it from their base classes.

# Unexpected errors
An unexpected error is one that nobody planned for: a failed `PRECONDITION`, an exception that wasn't translated, or no memory. It is always written to the log, with what the program did just before it. The program then carries on only where it is known that nothing was damaged:

Where the error happened | What the program does
---|---
Inside an edit that was put back completely | Clears the calculated results, says that the change couldn't be made, and carries on
In a report, graph or other window that only reads the project | Shows the error in that window, clears the calculated results, and carries on ("Input views and output views")
In a dialog, but not in an edit | As below. The dialog ends as if it were canceled
Anywhere else, or when putting back fails | Tells the user that an internal error occurred and where the log is, offers to save, and closes

The program closes because it can't tell whether the project in memory is still right. A wrong result is worse than a closed program.

The project is saved in a recovery file next to the original, for example "Bridge (recovered).pgs", so a damaged project never replaces a good file. If that folder can't be written, or the project has no file yet, the recovery file goes in the Documents folder. The user should check it before using it.

An unexpected error in an importer or exporter always closes the program, and the message names the plug-in: it runs outside an edit, and can have changed anything.

The rules are in EAF, the same for every application: "After an unexpected error" in WBFL's Error Handling page.

`PGS::XShutDown` is for a failure after which the program can't go on, such as an agent that can't be created. It is rare. A bridge with errors is never a reason for it.

# For developers
## Exceptions
Class | Meaning | In the log
---|---|---
`PGS::XInput` | A change was refused. Has the reason, the place (span, girder, field) and the value | Warning
`PGS::XUnwind` | A request can't be completed. Has the reason and the cause | Error
`PGS::XShutDown` | The program can't go on | Critical, and a crash report

Throw them with `PGS_THROW_INPUT`, `PGS_THROW_UNWIND` and `PGS_THROW_SHUTDOWN` (`psgLib/PGSExceptions.h`). They are built on EAF's `XUnwind` and `XShutDown`, and don't need MFC. Don't log what you throw: the code that ends the request logs it, once.

PGSuper and XBeamRate no longer throw MFC's `CXUnwind` and `CXShutDown` (`THROW_UNWIND`, `THROW_SHUTDOWN`). The program still understands them, for plug-ins that others wrote. A plug-in that catches `CXUnwind*` from an agent must catch `const WBFL::EAF::XUnwind&` now.

These go away: `throw E_INVALIDARG`, `throw E_FAIL`, `CCatalogServerException` and TOGA's `TxDOTBrokerRetrieverException`.

## A function in the ProjectAgent that changes input
Check first, then change.

~~~{.cpp}
void CProjectAgentImp::SetSpanLength(SpanIndexType spanIdx, Float64 length)
{
   PRECONDITION_INDEX(spanIdx, GetSpanCount());              // the caller's mistake
   if (length <= 0)
      PGS_THROW_INPUT(InvalidValue, _T("The span length must be greater than zero"), {{_T("span"), spanIdx}, {_T("length"), length}}); // the user's

   EditScope edit(m_Edits, _T("Set span length"));
   m_BridgeDescription.SetSpanLength(spanIdx, length);
   edit.Commit();                                            // checks the project, then tells the other agents
}
~~~

- **Check before the `EditScope`.** If the function throws after the scope is open, an edit of the caller that surrounds it can't be kept any more.
- **Take only the data that changes.** `SetPierOrientation(pierIdx, orientation)` is better than a function that takes the whole pier. The caller of a function with the whole pier has to copy it, and overwrites everything else in it.
- **Do nothing if the value is the same,** so there isn't an empty step in the Undo list. `EditBridge` in `ProjectAgentBridgeEdits.cpp` does this for changes of the bridge.

These classes of the ProjectAgent do the work:

File | What it has
---|---
`ProjectInput.h` | The input that isn't part of the bridge description
`EditableProject` | The parts that an edit watches, the rules for the whole project, the events, and `TryOut`. The data stays in the classes it has always been in, and so does the file format
`ProjectEditCheck` | Checks of indices, keys and library names, with the messages
`ProjectAgentBridgeEdits.cpp` | The small changes of the bridge

**The file format isn't affected by edits.** The test `TheFileFormat_StaysTheSame` opens a PGSuper and a PGSplice project and saves them. The file has to be the same.

## Adding a rule
1. Put the rule with the data: the bridge description, the timeline, the library entry or the beam factory. Don't put it in a dialog, because scripts would not have it.
2. Add it to the `Validate(ValidationReport&)` of that data, such as `CDeckDescription2::Validate`, and give it a name, such as `PGS.Bridge.Pier.Order`. Scripts can look for the name, so don't change it later.
3. Add an **error** if the bridge can't be built (case 2). Add a **warning** for anything else (case 3).
4. Say which field, row or girder it is about, so the dialog can go there.
5. Check only values that are used. For example, a deck depth isn't checked if the bridge has no deck. A value that isn't used is kept, because the user can go back to it.
6. Use the functions of WBFL's `System/InputRules.h` (`RequirePositive`, `RequireZeroOrMore`, `RequireNumber`). They also refuse values that aren't numbers.
7. Write a test with a value that passes and one that doesn't, and a test that a refused edit leaves the project as it was.

~~~{.cpp}
if (nextPier.GetStation() <= pier.GetStation())
   report.AddError(_T("PGS.Bridge.Pier.Order"), GetPierOrderMessage(pier, nextPier));
~~~

`CEditableProject::Validate` calls the rules of the whole project. Changes that can only be judged when they are complete are refused there, at the end of the edit.

## Files with problems
A rule can be newer than a file. **Opening a file never fails because of a rule.**

- If the right value is clear, correct it when the file is opened, and add an informational item to the Status Center. Example: `RepairMissingBridgeLibraryEntries` replaces a haul truck that isn't in the library.
- If it isn't clear, leave the value. The problems are listed in the Status Center as **warnings**. With an error, reports and graphs that worked before would stop.
- An edit is refused only for errors that it adds. Otherwise the user couldn't change anything in such a project, not even the wrong value. The same goes for library names that were missing when the file was opened.

## Dialogs
A dialog works on its own copy of the data. On OK, or when a page is left, it asks the rules, shows the **first** problem, puts the cursor in that field (or selects the row of the grid) and stays open. A small table in the dialog says which rule belongs to which field. DDV functions stay for the format of a number and simple limits. XBeamRate's `DDV_Rules` is an example.

## Functions that return true or false
A function returns only if it did its job. Otherwise it throws. `bool` is only for an answer to a question (`IsExteriorGirder`, `Passed`), not for success. The error codes of the timeline (`TLM_...`), which the ProjectAgent ignores today, become rules.

## Plug-ins and extension agents
- **Importers** run in one edit (`IProjectEdit::Edit`). If the import fails, the project is as it was. An importer that makes a new project starts with an empty Undo list.
- **An error in a plug-in** is reported with the name of the plug-in. `Import` and `Export` return nothing if they worked, and throw if they didn't. If the user cancels, that is an answer, not an error. `PGS::CallPlugin` (`PGSuperAppPlugin/PluginCall.h`) calls them. A plug-in that can't be started is left out of the menu, and the others work. The rules for authors are in "Creating a Data Plugin".
- **An extension agent never refuses a change to the bridge.** If a change makes the extension's own input wrong, the change is kept and the Status Center shows the problem. The extension's results aren't available until it is corrected.
- **Exporters** that need a complete model, such as IFC, refuse a project with errors.

## Events
Events are sent after an edit is complete, never for an edit that was put back. An agent that receives one only clears its results. It doesn't calculate, show a message or change input, and it doesn't throw. Use an edit in place of `IEvents::HoldEvents` and `FirePendingEvents`. `CIEventsHolder` is gone: it sent the events even when the edit failed. A transaction doesn't have to hold events, because the transaction manager runs it in an edit.

**The events of an edit can't start another edit.** An agent that changes its own input because the bridge changed does so in `CompleteEdit`, before the edit is committed. Then both are one step.

## Messages outside dialogs
An agent, a loader or a library must not call `AfxMessageBox`, because nobody may be there. Use the notification service (`IEAFNotification` from the broker): it shows a message in a window and writes to the log and the `.err` file otherwise. If the question needs a window of its own, ask `INotificationService::CanAsk` first, and take a safe answer if there is no user. If a script or a host can know the answer beforehand, look for it with `INotificationService::GetAnswer` before asking. `psglibSetLibraryConflictChoice` is the example: a script chooses what happens to library entries that differ, and `psglibDealWithLibraryConflicts` asks only if nobody chose.

# Today and after the change
&nbsp; | Today | After
---|---|---
Input from scripts and plug-ins | Checked by the ProjectAgent. Some rules are still only in the dialogs | The same checks as the dialogs
An agent finds errors in the bridge | "Fatal Error in Bridge Agent", and the program closes | The request fails with the reason, and the program carries on
A failed request | The same failure is worded in several places, some with the reason -1 | One message, a reason, and one record in the log
What a script gets | A `RuntimeError` with a text | An error with the reason, the place and the value

# Checklist
- [ ] Bad values are refused before anything is changed
- [ ] The rule is with the data, and has a name and a test
- [ ] Changes of several steps are in one edit, with the name the user sees in the Undo list
- [ ] A test undoes and redoes the edit, and a test makes it fail and finds the project and the Undo list as they were
- [ ] The message says what, where and why, in the user's words and units
- [ ] The cause is kept when an exception is translated
- [ ] A calculation that fails leaves nothing in a cache
- [ ] No message boxes outside dialogs, and nothing logged that is also thrown
- [ ] "Checklist for every change" in WBFL's page

## Damaged files

A project file comes from outside of the program. Whatever is in it, the program opens it or refuses it with a message; it never crashes.

- A property, a unit or a library entry that must be there and isn't, an impossible count, and a number that isn't finite are load errors. The log has the property and its place in the file. `WBFL/devdocs/Error Handling.md`, "Loading files", lists the functions to use.
- Input that can be read but doesn't make sense is a finding. The project opens, and the Status Center lists it.
- Calculations can run while a file is opened. If the bridge can't be modeled, they throw `ModelHasErrors` with a message that says what to correct.
- `DamagedFileTests.cpp` in PGSuperUnitTests opens damaged copies of the test models. The changes are the same in each run. If one crashes, fix the cause and add its model, seed and index to `DamagedCopies_ThatOnceCrashed`.
- After a change to a loader, open the regression models with it. Some have odd values that are harmless, such as numbers from memory that wasn't initialized.

## Files with input that isn't valid

A file can break an input rule for two reasons, and they are handled differently (`ProjectAgent/InputRuleSet.h`).

| File | What happens |
|---|---|
| Old: the rule didn't exist, or was less strict, when the file was saved | It opens. The problem is a warning in the Status Center |
| Changed outside of the program, or damaged: the rule was there when the file was saved | It is refused with `XInput::Reason::FileNotFromProgram`. The message lists the errors |

The file tells which one it is. `ProjectSettings` has the property `InputRuleSet` (block version 2): the number of the set of rules that the file was saved with. Files without it are from before there were rules (0). A project that came with problems keeps its number until they are corrected, so a file that the program saved can always be opened again.

**When you add a rule, or make one stricter:** increase `InputRuleSet::Current`, and give the rule the new number in `GetSetOfRule`. Otherwise files that the last version saved are refused.

Someone who edits a file in the old format, or sets the number to 0, gets warnings. The program can't tell that file from an old one.

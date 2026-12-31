///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#pragma once

#include "ProjectInput.h"
#include <IFace/RoadwayData.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/LoadFactors.h>
#include <PsgLib/LibraryEditPart.h>
#include <PsgLib/LoadManager.h>
#include <EAF/EditableInput.h>

class CProjectAgentImp;

/// Makes every change to the project's input all or nothing, checked, and undoable.
///
/// The input stays in the variables of the project agent. This class knows which they are (its WatchedParts), how to put an earlier
/// value back, which rules the input must meet, and when to tell the others of a change. The rules themselves are with the data:
/// CBridgeDescription2::Validate and the functions it calls.
///
/// Each function of the agent that changes input looks like this:
/// ~~~
/// void CProjectAgentImp::SetFillet(Float64 fillet)
/// {
///    m_Check.NotNegative(fillet, _T("fillet"));               // 1. a value that is wrong on its own is refused at once
///    WBFL::EAF::EditScope edit(m_Edits, _T("Set fillet"));    // 2. from here on, an exception puts everything back
///    m_BridgeDescription.SetFillet(fillet);                   // 3. change the data
///    Fire_BridgeChanged();                                    //    held until the edit is committed
///    edit.Commit();                                           // 4. checks that the bridge can be built, records the Undo step, fires
/// }
/// ~~~
/// To make several changes one step, open a scope around them. The checks of 4 are then done once, at the end, so the changes can
/// be made in any order. Transactions (IEAFTransactions::Execute) run in such a scope.
///
/// An event handler can't change the input: the edit that it is told of is being committed.
class CEditableProject : public WBFL::EAF::EditableInput
{
public:
   explicit CEditableProject(CProjectAgentImp& agent);

   /// Returns true while the events of a committed edit are fired. What follows from the edit is up to date by then (CompleteEdit).
   bool IsFiringEvents() const noexcept { return m_bFiringEvents; }

   std::_tstring GetEditLogCategory() const override;

   /// Returns the errors as warnings. An error in the Status Center stops the reports, but these problems came with the file (an edit
   /// can't add one), and the project was calculated with them before there were rules.
   WBFL::System::ValidationReport GetProblemsToList() const override;

   /// See IProjectEdit::UpdateAgents
   void UpdateAgents();

   /// See IProjectEdit::TryOut
   void TryOut(const std::function<void()>& change, const std::function<void()>& calculate);

protected:
   void CompleteEdit() override;
   void Validate(WBFL::System::ValidationReport& report) const override;
   WBFL::System::ValidationReport GetAddedErrors(const WBFL::System::ValidationReport& before, const WBFL::System::ValidationReport& after) const override;
   [[noreturn]] void RefuseEdit(const WBFL::System::ValidationReport& added) const override;
   void HoldEvents() override;
   void FireHeldEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed) override;
   void CancelHeldEvents() noexcept override;
   bool IsRollbackComplete() const noexcept override { return !m_RollbackFailure; }

private:
   CProjectAgentImp& m_Agent;
   bool m_bFiringEvents = false;
   bool m_bTryingOut = false;             // the open edit is a trial of the program, that is never committed (TryOut)
   Uint32 m_EventsOfOpenEdit = 0;         // what the agents were told before the open edit is committed (UpdateAgents)
   std::exception_ptr m_RollbackFailure;  // why the agents couldn't be told that such an edit was put back

   void RequireAgentsUpToDate() const;

   // Fires the held events, also if nothing changed: the agents that heard of a change must hear that it was put back
   void FireEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed);

   template <class T> using Part = WBFL::EAF::WatchedPart<T>;

   // The libraries are first, because the others find the entries they use by name
   CLibraryEditPart m_Libraries;

   // The specification is before the bridge, because the strands of the bridge depend on its units
   Part<ProjectSpecification> m_Specification;
   Part<ProjectRating> m_Rating;
   Part<CBridgeDescription2> m_Bridge;
   Part<CLoadManager> m_UserLoads; // after the bridge, which has the timeline the loads are in
   Part<AlignmentData2> m_Alignment;
   Part<ProfileData2> m_Profile;
   Part<RoadwaySectionData> m_RoadwaySections;
   Part<ProjectProperties> m_Properties;
   Part<ProjectEnvironment> m_Environment;
   Part<ProjectLiveLoads> m_LiveLoads;
   Part<ProjectLoadModifiers> m_LoadModifiers;
   Part<CLoadFactors> m_LoadFactors;
   Part<Float64> m_ConstructionLoad;
   Part<ProjectLosses> m_Losses;
};

/// Releases the library entries of the bridge while its data is changed, so the entries it has afterwards are counted, whatever changed.
///
/// Call UseAgain when the data is complete. If that isn't reached, because of an exception, the destructor uses the entries again.
/// Scopes can be nested.
class CBridgeLibraryEntryScope
{
public:
   explicit CBridgeLibraryEntryScope(CProjectAgentImp& agent);
   ~CBridgeLibraryEntryScope();
   CBridgeLibraryEntryScope(const CBridgeLibraryEntryScope&) = delete;
   CBridgeLibraryEntryScope& operator=(const CBridgeLibraryEntryScope&) = delete;

   /// Uses the entries that the bridge has now. Throws PGS::XInput if the bridge has the name of an entry that isn't in the library.
   void UseAgain();

private:
   CProjectAgentImp& m_Agent;
   bool m_bReleased = true;
};

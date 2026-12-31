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

#include "stdafx.h"
#include "EditableProject.h"
#include "ProjectAgentImp.h"
#include "LibraryEntryUse.h"
#include "ProjectEditCheck.h"
#include "StrengthCurveFitter.h"
#include <PsgLib/PGSExceptions.h>
#include <PsgLib/GirderLabel.h>
#include <PsgLib/LimitStateConcreteStrengthCriteria.h>
#include <PsgLib/PrestressLossCriteria.h>
#include <PsgLib/SpecificationCriteria.h>
#include <PsgLib/PTData.h>
#include <PgsExt\InputStatus.h>
#include <EAF/EAFStatusCenter.h>
#include <EAF/EAFUIIntegration.h>
#include <Hints.h>
#include <IFace/DocumentType.h>
#include <AgentTools.h>
#include <LRFD/BDSManager.h>
#include <LRFD/MBEManager.h>
#include <System/Flags.h>
#include <System/Logger.h>
#include <algorithm>
#include <format>
#include <utility>

using WBFL::System::ValidationReport;

namespace
{
   bool IsTimeStep(const SpecLibraryEntry* pEntry)
   {
      return pEntry && pEntry->GetPrestressLossCriteria().LossMethod == PrestressLossCriteria::LossMethodType::TIME_STEP;
   }
}

// How each part is put back, for a rollback, Undo and Redo. The events are held, and are cancelled if this is a rollback.
CEditableProject::CEditableProject(CProjectAgentImp& agent) :
   m_Agent(agent),
   m_Libraries(*this, agent.m_pLibMgr, [&agent](const auto& entries, bool bIsRollback) { agent.LibraryEntriesRestored(entries, bIsRollback); }),
   m_Specification(*this, agent.m_Specification, [&agent](auto&, const auto& value) { agent.RestoreSpecification(value); }),
   m_Rating(*this, agent.m_Rating, [&agent](auto&, const auto& value) { agent.RestoreRating(value); }),
   m_Bridge(*this, agent.m_BridgeDescription, [&agent](auto&, const auto& value) { agent.RestoreBridge(value); }),
   m_UserLoads(*this, agent.m_LoadManager, [&agent](auto& variable, const auto& value)
   {
      variable = value;
      variable.SetTimelineManager(agent.m_BridgeDescription.GetTimelineManager());
      agent.Fire_BridgeChanged(); // the loads can be on any girder
   }),
   m_Alignment(*this, agent.m_AlignmentData2, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_BridgeChanged(); }),
   m_Profile(*this, agent.m_ProfileData2, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_BridgeChanged(); }),
   m_RoadwaySections(*this, agent.m_RoadwaySectionData, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_BridgeChanged(); }),
   m_Properties(*this, agent.m_Properties, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_ProjectPropertiesChanged(); }),
   m_Environment(*this, agent.m_Environment, [&agent](auto& variable, const auto& value)
   {
      variable = value;
      agent.Fire_ExposureConditionChanged();
      agent.Fire_ClimateConditionChanged();
      agent.Fire_RelHumidityChanged();
   }),
   m_LiveLoads(*this, agent.m_LiveLoads, [&agent](auto&, const auto& value) { agent.RestoreLiveLoads(value); }),
   m_LoadModifiers(*this, agent.m_LoadModifiers, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_LoadModifiersChanged(); }),
   m_LoadFactors(*this, agent.m_LoadFactors, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_LoadModifiersChanged(); }),
   m_ConstructionLoad(*this, agent.m_ConstructionLoad, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_ConstructionLoadChanged(); }),
   m_Losses(*this, agent.m_Losses, [&agent](auto& variable, const auto& value) { variable = value; agent.Fire_OnLossParametersChanged(); })
{
}

std::_tstring CEditableProject::GetEditLogCategory() const
{
   return _T("PGS.Edits");
}

ValidationReport CEditableProject::GetProblemsToList() const
{
   ValidationReport list;
   for (const auto& entry : GetValidationReport().GetEntries())
   {
      if (entry.Severity == WBFL::System::ValidationSeverity::Info)
      {
         list.AddInfo(entry.Rule, entry.Message, entry.Context);
      }
      else
      {
         list.AddWarning(entry.Rule, entry.Message, entry.Context);
      }
   }
   return list;
}

void CEditableProject::CompleteEdit()
{
   if (!WBFL::System::IsAnySet(m_Agent.m_PendingEvents, EVT_BRIDGE | EVT_GIRDERFAMILY | EVT_SPECIFICATION))
   {
      return;
   }

   // The bridge is as a copy of it would be. Otherwise Undo, which puts back a copy, could leave other values than there were
   {
      CBridgeLibraryEntryScope entries(m_Agent);
      m_Agent.m_BridgeDescription.CopyDownSharedInput();
      entries.UseAgain();
   }

   // Without a time-step analysis the user doesn't define the timeline. It is made from the bridge and the project criteria.
   if (m_Agent.m_Specification.pEntry && !IsTimeStep(m_Agent.m_Specification.pEntry))
   {
      m_Agent.UpdatePrecastGirderBridgeTimelineEvents();
   }
   else if (m_Agent.m_Specification.pEntry)
   {
      // A curing time can have changed, or a segment can be made in another event
      CStrengthCurveFitter(m_Agent.m_BridgeDescription, m_Agent.m_Specification.pEntry->GetPrestressLossCriteria().TimeDependentConcreteModel).Refit();
   }
}

void CEditableProject::Validate(ValidationReport& report) const
{
   const auto* pEntry = m_Agent.m_Specification.pEntry;
   if (pEntry == nullptr)
   {
      return; // the project doesn't have its libraries yet
   }

   // Only the selected criteria matter. An entry that isn't used can wait until somebody wants to use it
   pEntry->Validate(report);
   GET_IFACE2(m_Agent.m_pBroker, IDocumentType, pDocType);
   if (pDocType->IsPGSpliceDocument() && !IsTimeStep(pEntry))
   {
      report.AddError(_T("PGS.Criteria.SplicedGirdersNeedTimeStep"),
         _T("The project criteria \"") + pEntry->GetName() + _T("\" doesn't use the time-step method for losses. It must be used for spliced girder bridges."), { {_T("project criteria"), pEntry->GetName()} });
   }

   const bool isStrengthAtTimeOfLoadingUsed = IsTimeStep(pEntry)
      && pEntry->GetLimitStateConcreteStrengthCriteria().LimitStateConcreteStrength == pgsTypes::lscStrengthAtTimeOfLoading;
   m_Agent.m_BridgeDescription.Validate(isStrengthAtTimeOfLoadingUsed, report);
   m_Agent.m_LoadManager.Validate(report);

   if (IsTimeStep(pEntry))
   {
      CStrengthCurveFitter(m_Agent.m_BridgeDescription, pEntry->GetPrestressLossCriteria().TimeDependentConcreteModel).Validate(report);
   }
}

ValidationReport CEditableProject::GetAddedErrors(const ValidationReport& before, const ValidationReport& after) const
{
   // An error of an old file also has the place in its message. When a span is added or removed the same error is in another span, or in
   // the new span that is a copy of it. That isn't an error the edit made: the wrong values were there before.
   const auto getValues = [](const WBFL::System::ValidationEntry& entry)
   {
      std::vector<std::_tstring> values;
      for (const auto& field : entry.Context)
      {
         static const std::_tstring places[]{ _T("pier"), _T("span"), _T("group"), _T("girder"), _T("segment"), _T("closure"), _T("temporary support") };
         if (std::find(std::begin(places), std::end(places), field.Name) == std::end(places)) values.push_back(field.Value);
      }
      return values;
   };

   ValidationReport added;
   for (const auto& entry : after.GetAddedErrors(before).GetEntries())
   {
      // A design uses gross section properties, also with the time-step method (UseDesignCriteria). The user can't select that
      if (m_bTryingOut && entry.Rule == _T("PGS.Criteria.TimeStepNeedsTransformed")) continue;

      const auto values = getValues(entry);
      const auto& others = before.GetEntries();
      const bool isCopy = !values.empty() && std::any_of(others.begin(), others.end(), [&](const auto& other) { return other.Rule == entry.Rule && getValues(other) == values; });
      if (!isCopy) added.AddError(entry.Rule, entry.Message, entry.Context);
   }
   return added;
}

void CEditableProject::RefuseEdit(const ValidationReport& added) const
{
   std::_tstring message;
   WBFL::System::ContextFields context;
   for (const auto& entry : added.GetEntries())
   {
      if (entry.Severity == WBFL::System::ValidationSeverity::Error)
      {
         message += (message.empty() ? _T("") : _T("\n")) + entry.Message;
         context.push_back({ _T("rule"), entry.Rule });
      }
   }
   PGS_THROW_INPUT(BridgeCantBeBuilt, message, context);
}

// Called when an edit begins
void CEditableProject::HoldEvents()
{
   RequireAgentsUpToDate();
   m_EventsOfOpenEdit = 0;
   m_Agent.HoldEvents();
}

void CEditableProject::FireHeldEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed)
{
   // The edit is over, and all the input is what it was, for example after OK without a change.
   // The events would only make the program calculate everything again and ask to save a project that hasn't changed.
   // An agent that heard of a change that was taken back later in the edit (UpdateAgents) must hear of that too.
   if (changed.empty() && m_EventsOfOpenEdit == 0)
   {
      m_Agent.CancelPendingEvents();
      return;
   }

   FireEvents(changed);
}

void CEditableProject::FireEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed)
{
   struct Firing
   {
      bool& bFlag;
      explicit Firing(bool& flag) : bFlag(flag) { bFlag = true; }
      ~Firing() { bFlag = false; }
   } firing(m_bFiringEvents);

   // The labels of piers are static data of pgsPierLabel for speed, so they must be set before anybody hears of the change
   const auto& bridge = m_Agent.m_BridgeDescription;
   pgsPierLabel::SetPierLabelSettings(bridge.GetDisplayStartSupportType(), bridge.GetDisplayEndSupportType(), bridge.GetDisplayStartingPierNumber());

   m_Agent.FirePendingEvents();

   // No event tells of an entry that isn't used. The project has changed nevertheless, and a library window can show the entry
   if (std::find(changed.begin(), changed.end(), &m_Libraries) != changed.end())
   {
      GET_IFACE2(m_Agent.m_pBroker, IEAFDocument, pDocument);
      pDocument->SetModified();
      pDocument->UpdateAllViews(nullptr, HINT_LIBRARYCHANGED);
   }
}

void CEditableProject::UpdateAgents()
{
   PRECONDITION(IsEditing());
   PRECONDITION(!m_bFiringEvents); // an event handler can't change the input

   CompleteEdit();
   CheckEdit();

   // An agent that fails can have changed its model before that, so the events are remembered first
   WBFL::System::SetFlags(m_EventsOfOpenEdit, m_Agent.m_PendingEvents);
   if (!m_Agent.m_PendingEventsHash.empty()) WBFL::System::SetFlags(m_EventsOfOpenEdit, EVT_BRIDGE); // a girder was changed
   try
   {
      FireEvents({});
   }
   catch (...) // conformance: goes on when the events of the edit are held again
   {
      m_Agent.HoldEvents();
      throw;
   }
   m_Agent.HoldEvents();
}

void CEditableProject::TryOut(const std::function<void()>& change, const std::function<void()>& calculate)
{
   PRECONDITION(!IsEditing()); // it would be a part of the open edit, which can still be committed
   {
      struct Trying
      {
         bool& bFlag;
         explicit Trying(bool& flag) : bFlag(flag) { bFlag = true; }
         ~Trying() { bFlag = false; }
      } trying(m_bTryingOut);

      WBFL::EAF::EditScope edit(*this, _T("Try out")); // isn't committed, so it puts the input back
      change();
      UpdateAgents();
      calculate();
   }
   RequireAgentsUpToDate();
}

void CEditableProject::RequireAgentsUpToDate() const
{
   if (m_RollbackFailure)
   {
      throw PGS::XShutDown(PGS::XShutDown::Reason::CorruptState, _T(__FILE__), __LINE__, {}, m_RollbackFailure);
   }
}

void CEditableProject::CancelHeldEvents() noexcept
{
   try
   {
      m_Agent.CancelPendingEvents();
   }
   catch (...) // conformance: the data is put back; a listener that can't cancel its events must not end the program
   {
      WBFL::System::Logger::Exception(GetEditLogCategory(), std::current_exception(), WBFL::System::LogSeverity::Error);
   }

   // The agents that heard of the edit before it was committed (UpdateAgents) must hear that everything is as before
   if (const auto events = std::exchange(m_EventsOfOpenEdit, 0); events != 0)
   {
      try
      {
         m_Agent.HoldEvents();
         WBFL::System::SetFlags(m_Agent.m_PendingEvents, events);
         if (WBFL::System::IsAnySet(events, EVT_BRIDGE)) m_Agent.m_PendingBridgeChangedHints.emplace_back(nullptr);
         FireEvents({});
      }
      catch (...) // conformance: a rollback can't throw. The next edit does (RequireAgentsUpToDate), because an agent can have an old model
      {
         m_RollbackFailure = std::current_exception();
         WBFL::System::Logger::Exception(GetEditLogCategory(), m_RollbackFailure, WBFL::System::LogSeverity::Error);
      }
   }
}

CBridgeLibraryEntryScope::CBridgeLibraryEntryScope(CProjectAgentImp& agent) : m_Agent(agent)
{
   m_Agent.ReleaseBridgeLibraryEntries(); // does nothing for the entries that an outer scope has released
}

CBridgeLibraryEntryScope::~CBridgeLibraryEntryScope()
{
   if (m_bReleased)
   {
      try
      {
         m_Agent.ReleaseBridgeLibraryEntries(); // those that came with the data that was changed so far
         m_Agent.UseBridgeLibraryEntries();
      }
      catch (...) // conformance: an exception is on its way already, and the edit is going to be rolled back
      {
         WBFL::System::Logger::Exception(_T("PGS.Edits"), std::current_exception(), WBFL::System::LogSeverity::Error);
      }
   }
}

void CBridgeLibraryEntryScope::UseAgain()
{
   m_Agent.UseBridgeLibraryEntries();
   m_bReleased = false;
   m_Agent.RequireBridgeLibraryEntries();
}

// The functions of the project agent that put back data with library entries. They are here because only edits use them.

void CProjectAgentImp::LibraryEntriesRestored(const std::vector<const WBFL::Library::LibraryEntry*>& entries, bool bIsRollback)
{
   // The names that the project has are put back with the project's data. This is for the values of the entries
   const auto isUsed = [&entries](const auto* pType)
   {
      using Entry = std::remove_pointer_t<decltype(pType)>;
      return std::any_of(entries.begin(), entries.end(), [](const auto* pEntry) { return 0 < pEntry->GetRefCount() && dynamic_cast<const Entry*>(pEntry); });
   };

   bool bIsAnyUsed = false;
   if (isUsed(static_cast<const SpecLibraryEntry*>(nullptr)))
   {
      UseSpecificationEdition();
      Fire_SpecificationChanged();
      bIsAnyUsed = true;
   }
   if (isUsed(static_cast<const RatingLibraryEntry*>(nullptr)))
   {
      UseRatingEdition();
      Fire_RatingSpecificationChanged();
      bIsAnyUsed = true;
   }
   if (isUsed(static_cast<const LiveLoadLibraryEntry*>(nullptr)))
   {
      Fire_LiveLoadChanged();
      bIsAnyUsed = true;
   }
   if (isUsed(static_cast<const GirderLibraryEntry*>(nullptr)) || isUsed(static_cast<const TrafficBarrierEntry*>(nullptr))
      || isUsed(static_cast<const DuctLibraryEntry*>(nullptr)) || isUsed(static_cast<const HaulTruckLibraryEntry*>(nullptr)))
   {
      Fire_BridgeChanged();
      bIsAnyUsed = true;
   }

   // The items are about the entries as they were, as when an entry is edited (pgsLibraryEntryObserver). A rollback doesn't come here with
   // other items than there were before the edit, and must not throw.
   if (bIsAnyUsed && !bIsRollback)
   {
      m_LibObserver.ClearStatusItems();
   }
}

void CProjectAgentImp::UpdatePrecastGirderBridgeTimelineEvents()
{
   auto& timeline = *m_BridgeDescription.GetTimelineManager();
   const CTimelineManager before(timeline);
   CreatePrecastGirderBridgeTimelineEvents();
   if (timeline == before)
   {
      timeline = before; // with the IDs that the events had, which others may have
      return;
   }

   // An event that is still there keeps its ID. The descriptions are unique, because the events are always made in the same way
   for (EventIndexType eventIdx = 0; eventIdx < timeline.GetEventCount(); eventIdx++)
   {
      auto* pEvent = timeline.GetEventByIndex(eventIdx);
      for (EventIndexType oldEventIdx = 0; oldEventIdx < before.GetEventCount(); oldEventIdx++)
      {
         const auto* pOldEvent = before.GetEventByIndex(oldEventIdx);
         if (_tcscmp(pEvent->GetDescription(), pOldEvent->GetDescription()) == 0)
         {
            pEvent->SetID(pOldEvent->GetID());
            break;
         }
      }
   }
}

void CProjectAgentImp::UseSpecificationEdition()
{
   const auto& criteria = m_Specification.pEntry->GetSpecificationCriteria();
   WBFL::LRFD::BDSManager::SetEdition(criteria.GetEdition());
   WBFL::LRFD::BDSManager::SetUnits(criteria.Units);
}

void CProjectAgentImp::UseRatingEdition()
{
   WBFL::LRFD::MBEManager::SetEdition(m_Rating.pEntry->GetSpecificationVersion());
}

void CProjectAgentImp::ChangeLibraries(const std::_tstring& name, const std::function<void()>& change)
{
   WBFL::EAF::EditScope edit(m_Edits, name);
   change();
   edit.Commit();
}

void CProjectAgentImp::RestoreBridge(const CBridgeDescription2& bridge)
{
   CBridgeLibraryEntryScope entries(*this);
   m_BridgeDescription = bridge; // everything, with IDs and indices
   m_LoadManager.SetTimelineManager(m_BridgeDescription.GetTimelineManager());
   entries.UseAgain();
   m_bUpdateJackingForce = true;
   Fire_BridgeChanged();
}

void CProjectAgentImp::RestoreSpecification(const ProjectSpecification& specification)
{
   PRECONDITION_NOT_NULL(m_pLibMgr);
   auto& library = *m_pLibMgr->GetSpecLibrary();
   CProjectEditCheck::LibraryEntry(library, specification.Name);

   auto* pOldEntry = std::exchange(m_Specification, specification).pEntry;
   use_library_entry(&m_LibObserver, m_Specification.Name, &m_Specification.pEntry, library);
   release_library_entry(&m_LibObserver, pOldEntry, library);

   UseSpecificationEdition();

   Fire_SpecificationChanged();
   Fire_BridgeChanged(); // the option for the effective flange width is about the bridge
}

void CProjectAgentImp::RestoreRating(const ProjectRating& rating)
{
   PRECONDITION_NOT_NULL(m_pLibMgr);
   auto& library = *m_pLibMgr->GetRatingLibrary();
   CProjectEditCheck::LibraryEntry(library, rating.Name);

   auto* pOldEntry = std::exchange(m_Rating, rating).pEntry;
   use_library_entry(&m_LibObserver, m_Rating.Name, &m_Rating.pEntry, library);
   release_library_entry(&m_LibObserver, pOldEntry, library);

   UseRatingEdition();

   Fire_RatingSpecificationChanged();
}

void CProjectAgentImp::RestoreLiveLoads(const ProjectLiveLoads& liveLoads)
{
   PRECONDITION_NOT_NULL(m_pLibMgr);
   auto& library = *m_pLibMgr->GetLiveLoadLibrary();
   for (const auto& selections : liveLoads.SelectedLiveLoads)
   {
      for (const auto& selection : selections)
      {
         if (selection.pEntry) CProjectEditCheck::LibraryEntry(library, selection.EntryName); // the live loads of the program aren't in the library
      }
   }

   const auto old = std::exchange(m_LiveLoads, liveLoads);
   for (auto& selections : m_LiveLoads.SelectedLiveLoads)
   {
      LiveLoadSelectionContainer used;
      for (auto selection : selections)
      {
         if (selection.pEntry) use_library_entry(&m_LibObserver, selection.EntryName, &selection.pEntry, library);
         used.insert(selection);
      }
      selections = std::move(used);
   }

   for (const auto& selections : old.SelectedLiveLoads)
   {
      for (const auto& selection : selections)
      {
         release_library_entry(&m_LibObserver, selection.pEntry, library);
      }
   }

   Fire_LiveLoadChanged();
}

void CProjectAgentImp::RequireBridgeLibraryEntries() const
{
   // Names that were missing already when the file was opened don't stop an edit. It didn't cause them, and the user couldn't change
   // anything in the bridge, not even the name that is missing.
   ForEachMissingBridgeLibraryEntry([this](const WBFL::Library::ILibrary& library, const std::_tstring& name)
   {
      if (!m_EntriesMissingInFile.contains({ library.GetDisplayName(), name })) CProjectEditCheck::LibraryEntry(library, name);
   });
}

void CProjectAgentImp::RepairMissingBridgeLibraryEntries()
{
   m_EntriesMissingInFile.clear();

   // Designs with a hauling method that doesn't use a truck (KDOT) used to replace the truck with "Unknown", and the file was saved like
   // that. Another hauling method needs a truck, so the girder gets the first one of the library.
   const auto& haulTrucks = *m_pLibMgr->GetHaulTruckLibrary();
   WBFL::Library::KeyListType trucks;
   haulTrucks.KeyList(trucks);
   std::set<std::_tstring> missingTrucks;
   for (GroupIndexType grpIdx = 0; grpIdx < m_BridgeDescription.GetGirderGroupCount() && !trucks.empty(); grpIdx++)
   {
      auto* pGroup = m_BridgeDescription.GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
      {
         auto* pGirder = pGroup->GetGirder(gdrIdx);
         for (SegmentIndexType segIdx = 0; segIdx < pGirder->GetSegmentCount(); segIdx++)
         {
            auto& handling = pGirder->GetSegment(segIdx)->HandlingData;
            if (handling.pHaulTruckLibraryEntry == nullptr && !handling.HaulTruckName.empty())
            {
               missingTrucks.insert(std::exchange(handling.HaulTruckName, trucks.front()));
               use_library_entry(&m_LibObserver, handling.HaulTruckName, &handling.pHaulTruckLibraryEntry, haulTrucks);
            }
         }
      }
   }

   GET_IFACE_NOCHECK(IEAFStatusCenter, pStatusCenter); // not used if no truck is missing
   for (const auto& name : missingTrucks)
   {
      const auto message = std::format(_T("The haul truck \"{}\" isn't in the library. \"{}\" is used in its place. Check the haul truck of the girders."), name, trucks.front());
      pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Library.HaulTruckReplaced"), message.c_str()));
   }

   // It isn't clear what to use for the others. The file is opened as it is, and the user is told once for each name.
   ForEachMissingBridgeLibraryEntry([&](const WBFL::Library::ILibrary& library, const std::_tstring& name)
   {
      if (m_EntriesMissingInFile.emplace(library.GetDisplayName(), name).second)
      {
         const auto message = std::format(_T("The {} library doesn't have the entry \"{}\" that the bridge uses. Select another one."), library.GetDisplayName(), name);
         pStatusCenter->Post(m_StatusGroupID, PGS::CreateStatus(PGS::Severity::Info, _T("PGS.Library.EntryMissing"), message.c_str()));
      }
   });
}

void CProjectAgentImp::ForEachMissingBridgeLibraryEntry(const std::function<void(const WBFL::Library::ILibrary& library, const std::_tstring& name)>& action) const
{
   if (m_pLibMgr == nullptr)
   {
      return;
   }

   // An entry is missing if there is a name, but the library didn't have an entry to go with it
   const auto require = [&action](const void* pEntry, const WBFL::Library::ILibrary& library, const std::_tstring& name)
   {
      if (pEntry == nullptr && !name.empty()) action(library, name);
   };

   const auto& bridge = m_BridgeDescription;
   const auto& girders = m_pLibMgr->GetGirderLibrary();
   const auto& haulTrucks = *m_pLibMgr->GetHaulTruckLibrary();
   const auto& ducts = *m_pLibMgr->GetDuctLibrary();
   const auto& barriers = m_pLibMgr->GetTrafficBarrierLibrary();

   if (bridge.UseSameGirderForEntireBridge()) // otherwise the bridge has a name that isn't used
   {
      require(bridge.GetGirderLibraryEntry(), girders, bridge.GetGirderName());
   }

   for (GroupIndexType grpIdx = 0; grpIdx < bridge.GetGirderGroupCount(); grpIdx++)
   {
      const auto* pGroup = bridge.GetGirderGroup(grpIdx);
      for (GirderIndexType gdrIdx = 0; gdrIdx < pGroup->GetGirderCount(); gdrIdx++)
      {
         const auto* pGirder = pGroup->GetGirder(gdrIdx);
         require(pGirder->GetGirderLibraryEntry(), girders, pGirder->GetGirderName());

         const auto* pPTData = pGirder->GetPostTensioning();
         for (DuctIndexType ductIdx = 0; ductIdx < pPTData->GetDuctCount(); ductIdx++)
         {
            require(pPTData->GetDuct(ductIdx)->pDuctLibEntry, ducts, pPTData->GetDuct(ductIdx)->Name);
         }

         for (SegmentIndexType segIdx = 0; segIdx < pGirder->GetSegmentCount(); segIdx++)
         {
            const auto* pSegment = pGirder->GetSegment(segIdx);
            require(pSegment->HandlingData.pHaulTruckLibraryEntry, haulTrucks, pSegment->HandlingData.HaulTruckName);
            for (DuctIndexType ductIdx = 0; ductIdx < pSegment->Tendons.GetDuctCount(); ductIdx++)
            {
               require(pSegment->Tendons.GetDuct(ductIdx)->pDuctLibEntry, ducts, pSegment->Tendons.GetDuct(ductIdx)->Name);
            }
         }
      }
   }

   for (const auto* pRailing : { bridge.GetLeftRailingSystem(), bridge.GetRightRailingSystem() })
   {
      require(pRailing->GetExteriorRailing(), barriers, pRailing->strExteriorRailing);
      if (pRailing->bUseInteriorRailing) require(pRailing->GetInteriorRailing(), barriers, pRailing->strInteriorRailing);
   }
}

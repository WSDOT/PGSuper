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


// The project agent: changing a project, with the real agents and without windows.
//
// The tests compare saved files. A file has all of the input, so nothing that an edit, a rollback or an Undo gets wrong is overlooked.

#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include "ProjectSession.h"
#include <IFace/Artifact.h>
#include <IFace/BeamFactory.h>
#include <IFace/BeamFamily.h>
#include <IFace/Bridge.h>
#include <IFace/GirderHandling.h>
#include <IFace/Project.h>
#include <IFace/RatingSpecification.h>
#include <PsgLib/BeamFamilyManager.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/GirderLabel.h>
#include <PsgLib/LoadFactors.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/PGSExceptions.h>
#include <PsgLib/CreepCriteria.h>
#include <PsgLib/DifferenceItem.h>
#include <PsgLib/DuctLibraryEntry.h>
#include <EAF/EAFUIIntegration.h>
#include <PsgLib/PointLoadData.h>
#include <PsgLib/SectionPropertiesCriteria.h>
#include <PsgLib/ShearCapacityCriteria.h>
#include <PsgLib/SpecificationCriteria.h>
#include <PsgLib/DistributedLoadData.h>
#include <PsgLib/MomentLoadData.h>
#include <PsgLib/PTData.h>
#include <psgLib/LibraryManager.h>
#include <PgsExt/GirderDesignArtifact.h>
#include <PgsExt/IgnoreRangeOfApplicability.h>
#include <System/XStructuredLoad.h>
#include <LRFD/BDSManager.h>
#include <LRFD/MBEManager.h>
#include <LRFD/StrandPool.h>
#include <AgentTools.h>
#include <algorithm>
#include <format>
#include <fstream>
#include <functional>
#include <limits>
#include <regex>
#include <sstream>
#include <tuple>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace
{
   using BrokerPtr = std::shared_ptr<WBFL::EAF::Broker>;

   struct Change
   {
      const wchar_t* Name;
      std::function<void(const BrokerPtr&)> Make;
   };

   const Float64 NotANumber = std::numeric_limits<Float64>::quiet_NaN();

   std::string GetFile(const PGSuperUnitTests::ProjectSession& session)
   {
      const auto path = std::filesystem::temp_directory_path() / (L"ProjectAgentTests" + std::to_wstring(::GetCurrentProcessId()) + L".tmp");
      session.GetDocument().Save(path);
      std::stringstream text;
      {
         // Another program, such as a virus scanner, can hold a file for a moment after it is written. Without this check
         // the text would be empty, and the test would report that Undo or the file is wrong.
         std::ifstream file(path, std::ios::binary);
         for (int i = 0; i < 100 && !file.is_open(); i++)
         {
            const auto error = _doserrno;
            Microsoft::VisualStudio::CppUnitTestFramework::Logger::WriteMessage((L"The saved file can't be opened yet, system error " + std::to_wstring(error) + L"\n").c_str());
            ::Sleep(50);
            file.clear();
            file.open(path, std::ios::binary);
         }
         Assert::IsTrue(file.is_open(), L"The saved file can't be opened");
         text << file.rdbuf();
      }
      Assert::IsFalse(text.str().empty(), L"The saved file is empty");
      std::error_code error; // a stray temporary file isn't a failed test
      std::filesystem::remove(path, error);

      auto result = text.str();
      const auto start = result.find("<TimeStamp>"); // when it was saved
      if (start != std::string::npos) result.erase(start, result.find("</TimeStamp>") - start);
      return result;
   }

   // The first line that is different, for the message of a failed test
   std::wstring GetDifference(const std::string& expected, const std::string& actual)
   {
      std::istringstream a(std::regex_replace(expected, std::regex("><"), ">\n<")), c(std::regex_replace(actual, std::regex("><"), ">\n<")); // an element on each line
      std::string x, y;
      while (true)
      {
         const bool bX = (bool)std::getline(a, x), bY = (bool)std::getline(c, y);
         if (!bX && !bY) return L"";
         if (!bX || !bY || x != y) return std::wstring(x.begin(), x.end()) + L" -> " + std::wstring(y.begin(), y.end());
      }
   }

   CBridgeDescription2 GetBridge(const BrokerPtr& pBroker)
   {
      GET_IFACE2(pBroker, IBridgeDescription, pBridge);
      return *pBridge->GetBridgeDescription();
   }

   // One of each kind of change. They work for both models
   const std::vector<Change> Changes
   {
      { L"names", [](const auto& pBroker) { GET_IFACE2(pBroker, IProjectProperties, p); p->SetBridgeName(_T("Test")); } },
      { L"comments", [](const auto& pBroker) { GET_IFACE2(pBroker, IProjectProperties, p); p->SetComments(_T("Test")); } },
      { L"humidity", [](const auto& pBroker) { GET_IFACE2(pBroker, IEnvironment, p); p->SetRelHumidity(61); } },
      { L"climate", [](const auto& pBroker) { GET_IFACE2(pBroker, IEnvironment, p); p->SetClimateCondition(p->GetClimateCondition() == pgsTypes::ClimateCondition::Cold ? pgsTypes::ClimateCondition::Moderate : pgsTypes::ClimateCondition::Cold); } },
      { L"connection geometry", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetConnectionGeometry(0, pgsTypes::Ahead, 0.21, ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier, 0.31, ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier); } },
      { L"alignment", [](const auto& pBroker) { GET_IFACE2(pBroker, IRoadwayData, p); auto data = p->GetAlignmentData2(); data.Direction += 0.1; data.CompoundCurves.push_back({ 100, 0.2, 5000, 10, 20, false }); p->SetAlignmentData2(data); } },
      { L"profile", [](const auto& pBroker) { GET_IFACE2(pBroker, IRoadwayData, p); auto data = p->GetProfileData2(); data.Grade += 0.01; p->SetProfileData2(data); } },
      { L"crown slope", [](const auto& pBroker) { GET_IFACE2(pBroker, IRoadwayData, p); auto data = p->GetRoadwaySectionData(); if (data.RoadwaySectionTemplates.empty()) data.RoadwaySectionTemplates.push_back({}); data.RoadwaySectionTemplates.front().LeftSlope -= 0.01; p->SetRoadwaySectionData(data); } },
      { L"span length", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetSpanLength(0, p->GetBridgeDescription()->GetSpan(0)->GetSpanLength() + 0.5); } },
      { L"pier station", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->MovePier(0, p->GetBridgeDescription()->GetPier(0)->GetStation() - 0.5, pgsTypes::AdjustNextSpan); } },
      { L"haunch input", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetHaunchInputDepthType(p->GetHaunchInputDepthType() == pgsTypes::hidACamber ? pgsTypes::hidHaunchDirectly : pgsTypes::hidACamber); } },
      { L"fillet", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetFillet(0.021); } },
      { L"sacrificial depth", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto deck = *p->GetDeckDescription(); deck.SacrificialDepth += 0.001; p->SetDeckDescription(deck); } },
      { L"left lifting point", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentLifting, p); p->SetLiftingLoopLocations(CSegmentKey(0, 0, 0), 1.23, 1.34); } },
      { L"truck support", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentHauling, p); p->SetTruckSupportLocations(CSegmentKey(0, 0, 0), 2.23, 2.34); } },
      { L"concrete", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentData, p); auto material = *p->GetSegmentMaterial(CSegmentKey(0, 0, 0)); material.Concrete.MaxAggregateSize += 0.001; p->SetSegmentMaterial(CSegmentKey(0, 0, 0), material); } },
      { L"stirrup grade", [](const auto& pBroker) { GET_IFACE2(pBroker, IShear, p); p->SetSegmentStirrupMaterial(CSegmentKey(0, 0, 0), WBFL::Materials::Rebar::Type::A706, WBFL::Materials::Rebar::Grade::Grade60); } },
      { L"rebar grade", [](const auto& pBroker) { GET_IFACE2(pBroker, ILongitudinalRebar, p); p->SetSegmentLongitudinalRebarMaterial(CSegmentKey(0, 0, 0), WBFL::Materials::Rebar::Type::A706, WBFL::Materials::Rebar::Grade::Grade60); } },
      { L"number of girders", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderCount(p->GetBridgeDescription()->GetGirderCount() + 1); } },
      { L"whole bridge", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto bridge = GetBridge(pBroker); bridge.SetAlignmentOffset(1.5); p->SetBridgeDescription(bridge); } },
      { L"added span", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->InsertSpan(p->GetPierCount() - 1, pgsTypes::Ahead, 30, nullptr, nullptr, true, 1); } },
      { L"condition factor of a girder", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetGirderConditionFactor(CSegmentKey(0, 0, 0), pgsTypes::cfOther, 0.93); } },
      { L"condition factor of the deck", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetDeckConditionFactor(pgsTypes::cfOther, 0.94); } },
      { L"system factor", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetSystemFactorFlexure(0.95); } },
      { L"traffic", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetADTT(1234); } },
      { L"rating load factor", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetDeadLoadFactor(pgsTypes::StrengthI_Inventory, 1.33); } },
      { L"analysis type", [](const auto& pBroker) { GET_IFACE2(pBroker, ISpecification, p); p->SetAnalysisType(p->GetAnalysisType() == pgsTypes::Envelope ? pgsTypes::Continuous : pgsTypes::Envelope); } },
      { L"load modifier", [](const auto& pBroker) { GET_IFACE2(pBroker, ILoadModifiers, p); p->SetDuctilityFactor(ILoadModifiers::Level::High, 1.05); } },
      { L"load factor", [](const auto& pBroker) { GET_IFACE2(pBroker, ILoadFactors, p); auto factors = *p->GetLoadFactors(); factors.SetDC(pgsTypes::StrengthI, 0.91, 1.31); p->SetLoadFactors(factors); } },
      { L"construction load", [](const auto& pBroker) { GET_IFACE2(pBroker, IUserDefinedLoadData, p); p->SetConstructionLoad(p->GetConstructionLoad() + 123); } },
      { L"impact", [](const auto& pBroker) { GET_IFACE2(pBroker, ILiveLoads, p); p->SetTruckImpact(pgsTypes::lltDesign, 0.35); } },
      { L"live load", [](const auto& pBroker) { GET_IFACE2(pBroker, ILiveLoads, p); p->SetLiveLoadNames(pgsTypes::lltDesign, { _T("HL-93"), _T("Fatigue") }); } },
      { L"losses", [](const auto& pBroker) { GET_IFACE2(pBroker, ILossParameters, p); p->SetTendonPostTensionParameters(0.01, 0.0003, 0.21); } },
      { L"point load", [](const auto& pBroker)
         {
            GET_IFACE2(pBroker, IUserDefinedLoadData, p); GET_IFACE2(pBroker, IBridgeDescription, pBridge);
            CPointLoadData load; load.m_SpanKey = CSpanKey(0, 0); load.m_Magnitude = 1000; load.m_Location = 0.4; load.m_Fractional = true;
            p->AddPointLoad(pBridge->GetTimelineManager()->GetRailingSystemLoadEventID(), load);
         } },
      { L"alignment offset", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetAlignmentOffset(p->GetBridgeDescription()->GetAlignmentOffset() + 0.5); } },
      { L"pier labels", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierDisplaySettings(pgsTypes::desPier, pgsTypes::desPier, 7); } },
      { L"reference girder", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetReferenceGirder(0, 1.25, pgsTypes::omtBridge); } },
      { L"railing system", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto railing = *p->GetBridgeDescription()->GetLeftRailingSystem(); railing.bUseSidewalk = true; railing.Width = 1.7; railing.LeftDepth = railing.RightDepth = 0.15; p->SetRailingSystem(pgsTypes::tboLeft, railing); } },
      { L"pier orientation", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierOrientation(0, _T("12 L")); } },
      { L"pier model", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto concrete = p->GetPier(1)->GetConcrete(); concrete.Fc *= 1.1; p->SetPierModel(1, pgsTypes::pmtPhysical, pgsTypes::cftPinned, concrete); } },
      { L"pier diaphragm", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierDiaphragmData(0, pgsTypes::Ahead, 1.11, 0.33, ConnectionLibraryEntry::DiaphragmLoadType::DontApply, 0); } },
      { L"typed-in distribution factors", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); GET_IFACE2(pBroker, IProjectEdit, pEdit); auto edit = pEdit->Edit(_T("Distribution factors"));
            p->SetLiveLoadDistributionFactorMethod(pgsTypes::DirectlyInput);
            p->SetPositiveMomentLLDF(0, 0, pgsTypes::StrengthI, 0.61); p->SetNegativeMomentLLDF(0, 0, pgsTypes::FatigueI, 0.62); p->SetShearLLDF(0, 1, pgsTypes::StrengthI, 0.63); p->SetPierNegativeMomentLLDF(1, 0, pgsTypes::StrengthI, 0.64);
            edit.Commit(); } },
      { L"physical pier", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); GET_IFACE2(pBroker, IProjectEdit, pEdit); auto edit = pEdit->Edit(_T("Physical pier"));
            p->SetPierModel(1, pgsTypes::pmtPhysical, pgsTypes::cftFixed, p->GetPier(1)->GetConcrete()); p->SetCrossBeamWidth(1, 1.9); p->SetCrossBeamDimensions(1, pgsTypes::stRight, 1.6, 0.4, 1.2, 0.1, 1.4);
            p->SetColumnCount(1, 3); p->SetColumnSpacing(1, 1, 4.2); auto column = p->GetPier(1)->GetColumnData(2); column.SetColumnShape(CColumnData::cstCircle); column.SetColumnDimensions(1.3, 1.3); p->SetColumnData(1, 2, column);
            p->SetColumnTransverseOffset(1, 2, 0.7, pgsTypes::omtBridge); edit.Commit(); } },
   };

   // Changes that need closure joints and temporary supports
   const std::vector<Change> SpliceChanges
   {
      { L"closure joint concrete", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); const CClosureKey key(0, 0, 0); auto material = p->GetClosureJointData(key)->GetConcrete(); material.MaxAggregateSize += 0.001; p->SetClosureJointMaterial(key, material); } },
      { L"temporary support orientation", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetTemporarySupportOrientation(0, _T("8 R")); } },
      { L"temporary support connection", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetTemporarySupportConnectionGeometry(0, 0.21, ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier, 0.42, ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier); } },
      { L"temporary support elevation", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetTemporarySupportElevationAdjustment(0, 0.011); } },
      { L"top flange thickening", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetTopFlangeThickening(CSegmentKey(0, 0, 0), pgsTypes::tftEnds, 0.013); } },
      { L"elapsed time", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetElapsedTime(0, 77); } },
      { L"geometry control event", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGeometryControlEventByIndex(p->GetEventCount() - 1, pgsTypes::gcaGeometryReportingEvent); } },
      { L"load rating event", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetLoadRatingEventByIndex(p->GetEventCount() - 1 == p->GetTimelineManager()->GetLoadRatingEventIndex() ? INVALID_INDEX : p->GetEventCount() - 1); } },
   };

   // Values that are wrong. Nothing may be left of them
   const std::vector<Change> WrongChanges
   {
      { L"humidity over 100%", [](const auto& pBroker) { GET_IFACE2(pBroker, IEnvironment, p); p->SetRelHumidity(101); } },
      { L"humidity not a number", [](const auto& pBroker) { GET_IFACE2(pBroker, IEnvironment, p); p->SetRelHumidity(NotANumber); } },
      { L"span length zero", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetSpanLength(0, 0); } },
      { L"span that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetSpanLength(99, 30); } },
      { L"pier that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->MovePier(INVALID_INDEX, 30, pgsTypes::AdjustNextSpan); } },
      { L"pier station not a number", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->MovePier(0, NotANumber, pgsTypes::AdjustNextSpan); } },
      { L"pier with unknown ID", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierByID(9999, *p->GetPier(0)); } },
      { L"bearing offset not a number", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetConnectionGeometry(0, pgsTypes::Ahead, 0.21, ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier, NotANumber, ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier); } },
      { L"negative fillet", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetFillet(-0.01); } },
      { L"no girders", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderCount(0); } },
      { L"too many girders", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderCount(1000000); } },
      { L"unknown girder", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderName(_T("There is no such girder")); } },
      { L"unknown girder in a whole bridge", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto bridge = GetBridge(pBroker); bridge.SetGirderName(_T("There is no such girder")); p->SetBridgeDescription(bridge); } },
      { L"unknown haul truck", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentHauling, p); p->SetHaulTruck(CSegmentKey(0, 0, 0), _T("There is no such truck")); } },
      { L"girder that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentHauling, p); p->SetTruckSupportLocations(CSegmentKey(0, 99, 0), 1, 1); } },
      { L"segment that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, ISegmentLifting, p); p->SetLiftingLoopLocations(CSegmentKey(0, 0, 99), 1, 1); } },
      { L"closure joint after the last segment", [](const auto& pBroker) { GET_IFACE2(pBroker, IShear, p); GET_IFACE2(pBroker, IBridgeDescription, pBridge); p->SetClosureJointShearData(CSegmentKey(0, 0, pBridge->GetBridgeDescription()->GetGirderGroup(GroupIndexType(0))->GetGirder(0)->GetSegmentCount() - 1), CShearData2()); } },
      { L"event that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetRailingSystemLoadEventByIndex(99); } },
      { L"event with unknown ID", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetLiveLoadEventByID(99999); } },
      { L"unknown project criteria", [](const auto& pBroker) { GET_IFACE2(pBroker, ISpecification, p); p->SetSpecification(_T("There is no such criteria")); } },
      { L"unknown rating criteria", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetRatingSpecification(_T("There is no such criteria")); } },
      { L"unknown live load", [](const auto& pBroker) { GET_IFACE2(pBroker, ILiveLoads, p); p->SetLiveLoadNames(pgsTypes::lltDesign, { _T("There is no such load") }); } },
      { L"pedestrian load for a rating", [](const auto& pBroker) { GET_IFACE2(pBroker, ILiveLoads, p); p->SetPedestrianLoadApplication(pgsTypes::lltLegalRating_Routine, ILiveLoads::PedDontApply); } },
      { L"limit state that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetDeadLoadFactor(pgsTypes::LimitState(999), 1); } },
      { L"system factor zero", [](const auto& pBroker) { GET_IFACE2(pBroker, IRatingSpecification, p); p->SetSystemFactorShear(0); } },
      { L"infinite losses", [](const auto& pBroker) { GET_IFACE2(pBroker, ILossParameters, p); p->SetFinalLosses(std::numeric_limits<Float64>::infinity()); } },
      { L"load on a span that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IUserDefinedLoadData, p); GET_IFACE2(pBroker, IBridgeDescription, pBridge); CPointLoadData load; load.m_SpanKey = CSpanKey(99, 0); p->AddPointLoad(pBridge->GetTimelineManager()->GetRailingSystemLoadEventID(), load); } },
      { L"load that doesn't exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IUserDefinedLoadData, p); p->DeletePointLoad(99); } },
      { L"bearings without a width", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto pier = *p->GetPier(0); auto bearing = *pier.GetBearingData(0, pgsTypes::Ahead); bearing.Length = -1; p->SetBearingData(&bearing); } },
      { L"alignment offset not a number", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetAlignmentOffset(NotANumber); } },
      { L"pier orientation of 90 degrees", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierOrientation(0, _T("90 L")); } },
      { L"pier orientation of 89 degrees", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierOrientation(0, _T("89 L")); } },
      { L"pier orientation that is not an angle", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierOrientation(0, _T("sideways")); } },
      { L"empty pier orientation", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPierOrientation(0, _T("")); } },
      { L"reference girder that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetReferenceGirder(99, 0, pgsTypes::omtBridge); } },
      { L"unknown railing", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto railing = *p->GetBridgeDescription()->GetRightRailingSystem(); railing.strExteriorRailing = _T("There is no such railing"); p->SetRailingSystem(pgsTypes::tboRight, railing); } },
      { L"sidewalk without a width", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); auto railing = *p->GetBridgeDescription()->GetRightRailingSystem(); railing.bUseSidewalk = true; railing.Width = 0; p->SetRailingSystem(pgsTypes::tboRight, railing); } },
      { L"girder family of an unknown girder", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderFamily(_T("There is no such girder")); } },
      { L"girders in the same place", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetGirderSpacing(0); } },
      { L"no columns", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetColumnCount(0, 0); } },
      { L"column that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetColumnData(0, 99, p->GetPier(0)->GetColumnData(0)); } },
      { L"column space that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetColumnSpacing(0, 99, 3); } },
      { L"cross beam without a width", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetCrossBeamWidth(0, 0); } },
      { L"distribution factor of a girder that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetShearLLDF(0, 99, pgsTypes::StrengthI, 0.5); } },
      { L"negative distribution factor", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetPositiveMomentLLDF(0, 0, pgsTypes::StrengthI, -0.5); } },
      { L"elapsed time after the last event", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetElapsedTime(p->GetEventCount() - 1, 7); } },
      { L"negative elapsed time", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetElapsedTime(0, -7); } },
      { L"event to remove that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->RemoveTimelineEvent(99); } },
      { L"two wrong and right changes", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); GET_IFACE2(pBroker, IProjectEdit, pEdit); auto edit = pEdit->Edit(_T("Test")); p->SetAlignmentOffset(9); p->SetCrossBeamWidth(0, -1); edit.Commit(); } },
      { L"temporary support that does not exist", [](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetTemporarySupportElevationAdjustment(99, 0.01); } },
   };

   // Shared values are copied down to the parts of the bridge in the first edit, so a file of an old version changes in values that
   // aren't used (CBridgeDescription2::CopyDownSharedInput)
   void MakeFirstEdit(const PGSuperUnitTests::ProjectSession& session)
   {
      GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
      pBridge->SetFillet(pBridge->GetFillet() + 0.001);
      session.GetTxnManager().Undo();
      session.GetTxnManager().Clear();
   }

   void RunChanges(const wchar_t* model, const std::vector<Change>& changes = Changes)
   {
      std::wstring failures;
      PGSuperUnitTests::ProjectSession session(PGSuperUnitTests::ProjectSession::GetModelFolder() / model);
      const auto& pBroker = session.GetBroker();
      auto& mgr = session.GetTxnManager();
      MakeFirstEdit(session);
      for (const auto& change : changes)
      {
         const auto fail = [&](const std::wstring& what) { failures += std::wstring(L"\n") + change.Name + L": " + what; };
         try
         {
            const auto before = GetFile(session);
            const auto nBefore = mgr.GetTxnCount();
            change.Make(pBroker);
            const auto after = GetFile(session);
            if (after == before) fail(L"changed nothing");
            if (mgr.GetTxnCount() != nBefore + 1) { fail(L"isn't one step in the Undo list"); continue; }
            mgr.Undo();
            if (const auto difference = GetDifference(before, GetFile(session)); !difference.empty()) fail(L"Undo left " + difference);
            mgr.Redo();
            if (const auto difference = GetDifference(after, GetFile(session)); !difference.empty()) fail(L"Redo left " + difference);
            mgr.Undo();
         }
         catch (const WBFL::System::XBase& e) { fail(L"threw " + e.GetErrorMessage()); }
      }
      Assert::IsTrue(failures.empty(), failures.c_str());
   }

   // Making a change that has been made already isn't a step in the Undo list, and doesn't make the project one that must be saved
   void RunChangesAgain(const wchar_t* model)
   {
      std::wstring failures;
      int nSame = 0;
      PGSuperUnitTests::ProjectSession session(PGSuperUnitTests::ProjectSession::GetModelFolder() / model);
      auto& mgr = session.GetTxnManager();
      GET_IFACE2(session.GetBroker(), IEAFDocument, pDocument);
      MakeFirstEdit(session);
      for (const auto& change : Changes)
      {
         try
         {
            change.Make(session.GetBroker());
            const auto before = GetFile(session);
            const auto nBefore = mgr.GetTxnCount();
            pDocument->SetModified(FALSE);
            change.Make(session.GetBroker());
            if (GetFile(session) == before) // it isn't for those that add something each time
            {
               nSame++;
               if (mgr.GetTxnCount() != nBefore) failures += std::wstring(L"\n") + change.Name + L": is in the Undo list";
               if (pDocument->IsModified()) failures += std::wstring(L"\n") + change.Name + L": the project must be saved";
            }
         }
         catch (const PGS::XInput&) {} // can't be made twice, or not after the changes before it
      }
      Logger::WriteMessage(std::format(L"{} of {} changes were made again", nSame, std::size(Changes)).c_str());
      Assert::IsTrue(20 < nSame);
      Assert::IsTrue(failures.empty(), failures.c_str());
   }

   void RunWrongChanges(const wchar_t* model)
   {
      std::wstring failures;
      PGSuperUnitTests::ProjectSession session(PGSuperUnitTests::ProjectSession::GetModelFolder() / model);
      MakeFirstEdit(session);
      const auto before = GetFile(session);
      for (const auto& change : WrongChanges)
      {
         const auto fail = [&](const std::wstring& what) { failures += std::wstring(L"\n") + change.Name + L": " + what; };
         try
         {
            change.Make(session.GetBroker());
            fail(L"wasn't refused");
         }
         catch (const PGS::XInput& e) { if (e.GetUserMessage().empty()) fail(L"no message"); }
         catch (const WBFL::System::XBase& e) { fail(L"wrong exception " + e.GetErrorMessage()); }
         if (const auto difference = GetDifference(before, GetFile(session)); !difference.empty()) { fail(L"left " + difference); break; }
         if (session.GetTxnManager().CanUndo()) { fail(L"is in the Undo list"); break; }
      }
      Assert::IsTrue(failures.empty(), failures.c_str());
   }
}

namespace PGSuperUnitTests
{
   const CConcreteMaterial& GetConcrete(const ProjectSession& session)
   {
      GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
      return pBridge->GetPrecastSegmentData(CSegmentKey(0, 0, 0))->Material.Concrete;
   }

   void ChangeConcrete(const ProjectSession& session, const std::function<void(CConcreteMaterial&)>& change)
   {
      GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
      auto bridge = *pBridge->GetBridgeDescription();
      for (GirderIndexType i = 0; i < bridge.GetGirderGroup(GroupIndexType(0))->GetGirderCount(); i++) change(bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(i)->GetSegment(0)->Material.Concrete);
      pBridge->SetBridgeDescription(bridge);
   }

   // Changes the time from stressing to release and the curing time of the segments, in days
   void SetCuringTime(const ProjectSession& session, Float64 relaxationTime, Float64 curingTime)
   {
      GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
      auto event = *pBridge->GetEventByIndex(0);
      Assert::IsTrue(event.GetConstructSegmentsActivity().IsEnabled());
      event.GetConstructSegmentsActivity().SetRelaxationTime(relaxationTime);
      event.GetConstructSegmentsActivity().SetTotalCuringDuration(curingTime);
      pBridge->SetEventByIndex(0, event);
   }

   void SetCuringTime(const ProjectSession& session, Float64 days) { SetCuringTime(session, days, days); }

   // The change is refused because of this rule
   void CheckRefused(const std::_tstring& rule, const std::function<void()>& change)
   {
      try
      {
         change();
         Assert::Fail((rule + _T(": the change was accepted")).c_str());
      }
      catch (const PGS::XInput& e)
      {
         const auto& context = e.GetContext();
         Assert::IsTrue(std::any_of(context.begin(), context.end(), [&](const auto& field) { return field.Value == rule; }), e.GetUserMessage().c_str());
      }
   }

   int CountStatusItems(ProjectSession& session, const std::wstring& text)
   {
      auto& statusCenter = session.GetDocument().GetStatusCenter();
      int nItems = 0;
      for (IndexType i = 0; i < statusCenter.Count(); i++)
      {
         if (statusCenter.GetEntry(statusCenter.GetItems()[i]).Finding.Message.find(text) != std::wstring::npos) nItems++;
      }
      return nItems;
   }

   TEST_CLASS(ProjectAgentTests)
   {
   public:
      TEST_METHOD(AProject_Opens)
      {
         for (const auto* model : { L"SimpleSpan.pgs", L"SplicedGirder.spl" })
         {
            ProjectSession session(ProjectSession::GetModelFolder() / model);
            GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
            Assert::IsTrue(0 < pBridge->GetSpanCount());
            Assert::IsFalse(session.GetTxnManager().CanUndo()); // opening a file isn't an edit
         }
      }

      TEST_METHOD(TheFileFormat_StaysTheSame)
      {
         // The models were saved by the program. If this fails, the format has changed: older files must still open, and the
         // versions of the changed units must go up. Only then save the models again, twice: haunch depths that the model doesn't use are
         // filled in the second time a file is opened.
         for (const auto* model : { L"SimpleSpan.pgs", L"SplicedGirder.spl" })
         {
            const auto path = ProjectSession::GetModelFolder() / model;
            std::ifstream stream(path, std::ios::binary);
            std::stringstream original;
            original << stream.rdbuf();

            // The header has the version of the program and the time. The number of the rule set goes up with every new rule. The events of a project without time steps are made again each time
            // it is opened, and get the next numbers that no other bridge of this process has.
            const auto withoutHeader = [](std::string text)
            {
               text = std::regex_replace(text, std::regex("(<TimelineEvent version=\"[0-9]+\">\\s*)<ID>[0-9]+</ID>"), "$1");
               text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
               return std::regex_replace(text, std::regex("<TimeStamp>[^<]*(</TimeStamp>)?|<InputRuleSet>[0-9]+</InputRuleSet>|<Version>[^<]*</Version>|</TimeStamp>"), "");
            };
            ProjectSession session(path);
            const auto difference = GetDifference(withoutHeader(original.str()), withoutHeader(GetFile(session)));
            Assert::AreEqual(std::wstring(), difference, model);
         }
      }

      TEST_METHOD(AnEdit_TellsTheAgentsOnce)
      {
         struct Listener : IBridgeDescriptionEventSink
         {
            int nBridge = 0, nOther = 0;
            HRESULT OnBridgeChanged(CBridgeChangedHint*) override { nBridge++; return S_OK; }
            HRESULT OnGirderFamilyChanged() override { nOther++; return S_OK; }
            HRESULT OnGirderChanged(const CGirderKey&, Uint32) override { nOther++; return S_OK; }
            HRESULT OnLiveLoadChanged() override { nOther++; return S_OK; }
            HRESULT OnLiveLoadNameChanged(LPCTSTR, LPCTSTR) override { nOther++; return S_OK; }
            HRESULT OnConstructionLoadChanged() override { nOther++; return S_OK; }
         };
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         const auto pListener = std::make_shared<Listener>();
         const auto& pBroker = session.GetBroker();
         const auto id = pBroker->RegisterEventSink<IBridgeDescriptionEventSink>(pListener);
         GET_IFACE2(pBroker, IBridgeDescription, pBridge);
         GET_IFACE2(pBroker, IProjectEdit, pEdit);

         const Float64 offset = pBridge->GetBridgeDescription()->GetAlignmentOffset();
         {
            auto edit = pEdit->Edit(_T("Two changes"));
            pBridge->SetAlignmentOffset(offset + 1);
            pBridge->SetPierOrientation(0, _T("5 L"));
            Assert::AreEqual(0, pListener->nBridge); // not before all is done
            edit.Commit();
         }
         Assert::AreEqual(1, pListener->nBridge);
         session.GetTxnManager().Undo();
         Assert::AreEqual(2, pListener->nBridge);

         // A transaction is an edit too. Those of the user interface don't have to hold the events themselves.
         struct TwoChanges : WBFL::EAF::Transaction
         {
            std::function<void(Float64)> Change;
            Float64 Before, After;
            void Execute() override { Change(After); }
            void Undo() override { Change(Before); }
            std::unique_ptr<WBFL::EAF::Transaction> CreateClone() const override 
            {
               auto clone = std::make_unique<TwoChanges>();
               clone->Change = Change;
               clone->Before = Before;
               clone->After = After;
               return clone;
            }
            std::_tstring Name() const override { return _T("Two changes"); }
            bool IsUndoable() const override { return true; }
            bool IsRepeatable() const override { return false; }
         };
         TwoChanges txn;
         txn.Before = offset;
         txn.After = offset + 2;
         txn.Change = [&](Float64 value)
         {
            pBridge->SetAlignmentOffset(value - 1);
            pBridge->SetAlignmentOffset(value);
            if (offset + 4 < value) pBridge->SetSpanLength(0, -1); // can't be done
         };
         session.GetTxnManager().Execute(txn);
         Assert::AreEqual(3, pListener->nBridge);
         session.GetTxnManager().Undo();
         Assert::AreEqual(4, pListener->nBridge);
         txn.After = offset + 5;
         Assert::ExpectException<PGS::XInput>([&] { session.GetTxnManager().Execute(txn); });
         Assert::AreEqual(4, pListener->nBridge); // nothing changed, so nobody is told
         Assert::AreEqual(offset, pBridge->GetBridgeDescription()->GetAlignmentOffset());
         pListener->nBridge = 2;

         pBridge->SetAlignmentOffset(offset); // the value it has
         {
            auto edit = pEdit->Edit(_T("Not committed"));
            pBridge->SetAlignmentOffset(offset + 1);
         }
         Assert::AreEqual(2, pListener->nBridge);
         Assert::AreEqual(0, pListener->nOther);
         pBroker->UnregisterEventSink<IBridgeDescriptionEventSink>(id);
      }

      TEST_METHOD(ALibraryEntryOfTheMasterLibrary_DoesntReplaceTheProjects)
      {
         // Nobody can be asked which of the two entries to use. With the master library's, the results of the project would be others.
         const auto file = ProjectSession::GetModelFolder() / L"SimpleSpan.pgs";
         std::_tstring name;
         {
            ProjectSession session(file);
            GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
            name = pSpecification->GetSpecification();
         }

         ProjectSession session(file, [&](psgLibraryManager& library)
            {
               library.GetSpecLibrary()->NewEntry(name.c_str()); // has default values
            });
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         Assert::AreEqual(name + _T(" (2)"), pSpecification->GetSpecification());
         Assert::IsFalse(session.GetMessages().empty());
         Assert::IsTrue(session.GetMessages().front().find(name) != std::_tstring::npos);
      }

      TEST_METHOD(TheMasterLibrary_ReplacesAnEntryOfTheProject_IfThatIsChosen)
      {
         const auto file = ProjectSession::GetModelFolder() / L"SimpleSpan.pgs";
         std::_tstring name;
         {
            ProjectSession session(file);
            GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
            name = pSpecification->GetSpecification();
         }
         const auto addEntry = [&](psgLibraryManager& library) { library.GetSpecLibrary()->NewEntry(name.c_str()); }; // has default values

         ProjectSession master(file, addEntry, LibraryConflictChoice::UseMaster);
         GET_IFACE2(master.GetBroker(), ISpecification, pMaster);
         Assert::AreEqual(name, pMaster->GetSpecification());
         GET_IFACE2(master.GetBroker(), ILibrary, pLibrary);
         const auto* pUsed = pLibrary->GetSpecEntry(name.c_str());
         Assert::IsTrue(SpecLibraryEntry().IsEqual(*pUsed));
         Assert::IsFalse(master.GetMessages().empty()); // the results can change
         Assert::AreEqual(1, CountStatusItems(master, _T("the project uses the entry of the master library now")));

         ProjectSession project(file, addEntry, LibraryConflictChoice::KeepProject);
         GET_IFACE2(project.GetBroker(), ISpecification, pProject);
         Assert::AreEqual(name + _T(" (2)"), pProject->GetSpecification());
         Assert::AreEqual(1, CountStatusItems(project, _T("the project keeps its entry, which is named \"") + name + _T(" (2)\"")));
      }

      TEST_METHOD(TheChoiceForLibraryConflicts_CanBePutBack)
      {
         class User : public WBFL::EAF::LoggingNotificationService
         {
            bool CanAsk() const override { return true; }
         } service;
         Assert::IsTrue(LibraryConflictChoice::Ask == psglibGetLibraryConflictChoice(service));
         Assert::IsTrue(LibraryConflictChoice::Ask == psglibSetLibraryConflictChoice(service, LibraryConflictChoice::UseMaster));
         Assert::IsTrue(LibraryConflictChoice::UseMaster == psglibGetLibraryConflictChoice(service));
         Assert::IsTrue(LibraryConflictChoice::UseMaster == psglibSetLibraryConflictChoice(service, LibraryConflictChoice::KeepProject));
         Assert::IsTrue(LibraryConflictChoice::KeepProject == psglibSetLibraryConflictChoice(service, LibraryConflictChoice::Ask));
         Assert::IsTrue(LibraryConflictChoice::Ask == psglibGetLibraryConflictChoice(service));
      }

      TEST_METHOD(AFileOfANewerVersion_IsntCalledABadFile)
      {
         std::ifstream stream(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs", std::ios::binary);
         std::stringstream original;
         original << stream.rdbuf();

         for (const auto& [text, replacement] : std::vector<std::pair<std::string, std::string>>{
            { "<Edition>AashtoLrfd2016", "<Edition>AashtoLrfd2099" }, // an edition of the specification
            { "<BridgeDescription version=\"", "<BridgeDescription version=\"99" } })     // the format of the bridge
         {
            auto content = original.str();
            const auto start = content.find(text);
            Assert::IsTrue(start != std::string::npos);
            content.replace(start, text.size(), replacement);
            const auto path = std::filesystem::temp_directory_path() / (L"NewerFile" + std::to_wstring(::GetCurrentProcessId()) + L".pgs");
            std::ofstream(path, std::ios::binary) << content;

            try
            {
               ProjectSession session(path);
               Assert::Fail(L"The file opened");
            }
            catch (const WBFL::System::XStructuredLoad& e)
            {
               std::filesystem::remove(path);
               Assert::IsTrue(WBFL::System::XStructuredLoad::Reason::BadVersion == e.GetReasonCode(), e.GetErrorMessage().c_str());
            }
         }
      }

      TEST_METHOD(EveryChange_CanBeUndone_PGSuper) { RunChanges(L"SimpleSpan.pgs"); }
      TEST_METHOD(EveryChange_CanBeUndone_PGSplice) { RunChanges(L"SplicedGirder.spl"); }
      TEST_METHOD(AChangeMadeAgain_IsNotAnUndoStep_PGSuper) { RunChangesAgain(L"SimpleSpan.pgs"); }
      TEST_METHOD(AChangeMadeAgain_IsNotAnUndoStep_PGSplice) { RunChangesAgain(L"SplicedGirder.spl"); }
      TEST_METHOD(AWrongValue_ChangesNothing_PGSuper) { RunWrongChanges(L"SimpleSpan.pgs"); }
      TEST_METHOD(AWrongValue_ChangesNothing_PGSplice) { RunWrongChanges(L"SplicedGirder.spl"); }

      TEST_METHOD(SeveralChanges_AreOneStep_OrNone)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         GET_IFACE2(session.GetBroker(), IEnvironment, pEnvironment);
         MakeFirstEdit(session);
         const auto before = GetFile(session);
         {
            auto edit = session.GetDocument().Edit(_T("Several changes"));
            pBridge->SetFillet(0.03);
            pEnvironment->SetRelHumidity(33);
            Assert::ExpectException<PGS::XInput>([&] { pBridge->SetSpanLength(0, -1); }); // refused before it changed anything
            pBridge->SetSpanLength(0, 31);
            // no Commit
         }
         Assert::IsTrue(before == GetFile(session));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         {
            auto edit = session.GetDocument().Edit(_T("Several changes"));
            pBridge->SetFillet(0.03);
            pEnvironment->SetRelHumidity(33);
            edit.Commit();
         }
         Assert::AreEqual(IndexType(1), session.GetTxnManager().GetTxnCount());
         session.GetTxnManager().Undo();
         Assert::IsTrue(before == GetFile(session));
      }

      // Files saved after a design with a hauling method without a truck have the truck "Unknown", which isn't in the library
      TEST_METHOD(AFileWithAnUnknownTruck_GetsOneFromTheLibrary)
      {
         ChangedModel model(L"SimpleSpan.pgs", "<HaulTruck>[^<]*</HaulTruck>", "<HaulTruck>Unknown</HaulTruck>");
         ProjectSession session(model.GetPath());
         GET_IFACE2(session.GetBroker(), ISegmentHauling, pHauling);
         GET_IFACE2(session.GetBroker(), ILibraryNames, pNames);
         std::vector<std::wstring> trucks;
         pNames->EnumHaulTruckNames(&trucks);
         Assert::AreEqual(trucks.front(), std::wstring(pHauling->GetHaulTruck(CSegmentKey(0, 0, 0))));
         Assert::AreEqual(1, CountStatusItems(session, L"\"Unknown\"")); // once, not for each girder

         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         pBridge->SetSpanLength(0, pBridge->GetSpan(0)->GetSpanLength() + 1); // the bridge can be changed
         session.GetTxnManager().Undo();
      }

      // It isn't clear which barrier to use, so the file is opened with the name it has
      TEST_METHOD(AFileWithAnUnknownBarrier_CanBeChanged)
      {
         ChangedModel model(L"SimpleSpan.pgs", "<ExteriorRailingName>[^<]*<", "<ExteriorRailingName>No such barrier<");
         ProjectSession session(model.GetPath());
         Assert::AreEqual(1, CountStatusItems(session, L"\"No such barrier\""));

         const auto before = GetFile(session);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         pBridge->SetFillet(pBridge->GetFillet() + 0.01);
         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));

         // another name that isn't in the library is still refused
         GET_IFACE2(session.GetBroker(), ISegmentHauling, pHauling);
         Assert::ExpectException<PGS::XInput>([&] { pHauling->SetHaulTruck(CSegmentKey(0, 0, 0), _T("There is no such truck")); });
         auto segment = *pBridge->GetPrecastSegmentData(CSegmentKey(0, 0, 0));
         segment.HandlingData.HaulTruckName = _T("There is no such truck");
         Assert::ExpectException<PGS::XInput>([&] { pBridge->SetPrecastSegmentData(CSegmentKey(0, 0, 0), segment); });
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
      }

      TEST_METHOD(AFileChangedOutsideOfTheProgram_IsRefusedIfItIsntValid)
      {
         // The program can't have saved this: the rule was there when the file was saved
         ChangedModel model(L"SimpleSpan.pgs", "<Fci>[^<]*</Fci>", "<Fci>99000000</Fci>");
         try
         {
            ProjectSession session(model.GetPath());
            Assert::Fail(L"The file was opened");
         }
         catch (const PGS::XInput& e)
         {
            Assert::IsTrue(PGS::XInput::Reason::FileNotFromProgram == e.GetReasonCode());
            Assert::IsTrue(e.GetUserMessage().find(_T("\n- ")) != std::_tstring::npos, e.GetUserMessage().c_str());
         }
      }

      TEST_METHOD(AnOldFileWithAProblem_CanBeSavedAndOpenedAgain)
      {
         // from before there were rules
         ChangedModel model(L"SimpleSpan.pgs", "<ProjectSettings version=\"2\">(<Units>[0-9]+</Units>)<InputRuleSet>2</InputRuleSet>", "<ProjectSettings version=\"1\">$1");
         ChangedModel old(model.GetPath().c_str(), "<Fci>[^<]*</Fci>", "<Fci>99000000</Fci>", L"Old");
         const auto path = std::filesystem::temp_directory_path() / (L"OldFile" + std::to_wstring(::GetCurrentProcessId()) + L".pgs");
         {
            ProjectSession session(old.GetPath());
            session.GetDocument().Save(path);
         }
         {
            ProjectSession again(path); // still has the problem, and the program did save it
            Assert::IsTrue(again.GetDocument().Validate().Contains(_T("PGS.Concrete.FciNotMoreThanFc")));
            Assert::IsTrue(GetFile(again).find("<InputRuleSet>0<") != std::string::npos);

            // corrected: from now on the file has to be valid
            GET_IFACE2(again.GetBroker(), IBridgeDescription, pBridge);
            auto bridge = *pBridge->GetBridgeDescription();
            for (GroupIndexType g = 0; g < bridge.GetGirderGroupCount(); g++)
               for (GirderIndexType i = 0; i < bridge.GetGirderGroup(g)->GetGirderCount(); i++)
                  bridge.GetGirderGroup(g)->GetGirder(i)->GetSegment(0)->Material.Concrete.Fci = 20000000;
            pBridge->SetBridgeDescription(bridge);
            Assert::IsTrue(GetFile(again).find("<InputRuleSet>3<") != std::string::npos);
         }
         std::filesystem::remove(path);
      }

      TEST_METHOD(AProblemOfTheFile_IsListed_AndDoesntStopOtherEdits)
      {
         // Reads a file in which the initial strength of the concrete is more than the final strength, as old files can have
         std::ifstream stream(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs", std::ios::binary);
         std::stringstream original;
         original << stream.rdbuf();
         auto content = std::regex_replace(original.str(), std::regex("<Fci>[^<]*</Fci>"), "<Fci>99000000</Fci>");
         content = std::regex_replace(content, std::regex("<InputRuleSet>2<"), "<InputRuleSet>0<"); // it is an old file
         const auto path = std::filesystem::temp_directory_path() / (L"FileWithProblem" + std::to_wstring(::GetCurrentProcessId()) + L".pgs");
         std::ofstream(path, std::ios::binary) << content;
         ProjectSession session(path);
         std::filesystem::remove(path);

         const auto rule = _T("PGS.Concrete.FciNotMoreThanFc");
         const auto report = session.GetDocument().Validate();
         Assert::IsTrue(report.Contains(rule));

         // Listed as warnings: with an error, the Status Center would stop the reports of a file that had them before
         auto& statusCenter = session.GetDocument().GetStatusCenter();
         Assert::IsTrue(report.GetCount() <= statusCenter.Count()); // it has other messages too
         Assert::IsTrue(WBFL::EAF::StatusSeverityType::Warning == statusCenter.GetSeverity());

         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         pBridge->SetFillet(0.03);
         pBridge->InsertSpan(pBridge->GetPierCount() - 1, pgsTypes::Ahead, 30, nullptr, nullptr, true, 1); // a copy of the span, with its problem

         // but another wrong value is refused
         GET_IFACE2(session.GetBroker(), ISegmentData, pSegment);
         auto material = *pSegment->GetSegmentMaterial(CSegmentKey(0, 0, 0));
         material.Concrete.Fc = -1;
         Assert::ExpectException<PGS::XInput>([&] { pSegment->SetSegmentMaterial(CSegmentKey(0, 0, 0), material); });
      }

      TEST_METHOD(ChangesOfSplicedGirders_CanBeUndone) { RunChanges(L"SplicedGirder.spl", SpliceChanges); }

      TEST_METHOD(GirderSpacing_IsInTheRangeOfTheGirder)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const auto* pSpacing = pBridge->GetPier(0)->GetGirderSpacing(pgsTypes::Ahead);
         const auto [minimum, maximum] = pSpacing->GetAllowableSpacing(0, 0.0);
         Assert::IsTrue(0 < minimum && minimum < maximum);

         // The minimum can be used, with the tolerance of the spacing grid, a millimeter. An I-beam has no real maximum.
         pBridge->SetGirderSpacing(minimum);
         pBridge->SetGirderSpacing(minimum - 0.0009);
         Assert::ExpectException<PGS::XInput>([&] { pBridge->SetGirderSpacing(minimum - 0.002); });
         Assert::AreEqual(minimum - 0.0009, pBridge->GetBridgeDescription()->GetGirderSpacing(), 1e-9);
      }

      TEST_METHOD(GirderSpacing_OfABoxBeamInAnOldFile_CantOverlap)
      {
         // Box beams with an overlay and a uniform spacing, which only old files can have. The spacing is from center to center.
         ProjectSession session(ProjectSession::GetModelFolder() / L"BoxBeamsWithOverlay.pgs");
         Assert::IsFalse(session.GetDocument().Validate().Contains(_T("PGS.Spacing.Girder")));
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const auto spacing = pBridge->GetBridgeDescription()->GetGirderSpacing();
         Assert::IsTrue(pgsTypes::sbsUniform == pBridge->GetBridgeDescription()->GetGirderSpacingType());
         pBridge->SetGirderSpacing(spacing + 0.1);
         CheckRefused(_T("PGS.Spacing.Girder"), [&] { pBridge->SetGirderSpacing(spacing - 0.1); });
      }

      TEST_METHOD(JointSpacing_OfAdjacentBeams_IsInTheRangeOfTheJoint)
      {
         ChangedModel model(L"BoxBeamsWithOverlay.pgs", "<Jmax>0</Jmax>", "<Jmax>0.0254</Jmax>"); // the largest joint
         ProjectSession session(model.GetPath());
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         auto bridge = *pBridge->GetBridgeDescription();
         bridge.SetGirderSpacingType(pgsTypes::sbsUniformAdjacent);
         bridge.SetGirderSpacing(0); // the girders touch each other, which isn't an error: this is the width of the joint
         pBridge->SetBridgeDescription(bridge);

         const auto [minimum, maximum] = pBridge->GetPier(0)->GetGirderSpacing(pgsTypes::Ahead)->GetAllowableSpacing(0, 0.0);
         Assert::AreEqual(0.0, minimum);
         Assert::AreEqual(0.0254, maximum, 1e-6);
         pBridge->SetGirderSpacing(maximum);
         CheckRefused(_T("PGS.Spacing.Joint"), [&] { pBridge->SetGirderSpacing(maximum + 0.01); });
         Assert::ExpectException<PGS::XInput>([&] { pBridge->SetGirderSpacing(-0.01); }); // not a width
      }

      TEST_METHOD(GirderSpacing_ThatGivesTheTopWidth_IsInTheRangeOfTheTopFlange)
      {
         // Ribbed girders touch each other and have no joints. The top flange is made as wide as the spacing.
         ProjectSession session(ProjectSession::GetModelFolder() / L"RibbedGirders.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         Assert::IsTrue(pgsTypes::sbsConstantAdjacent == pBridge->GetBridgeDescription()->GetGirderSpacingType());
         const auto& dimensions = pBridge->GetBridgeDescription()->GetGirderLibraryEntry()->GetDimensions();
         const auto getDimension = [&](const std::_tstring& name) { return std::find_if(dimensions.begin(), dimensions.end(), [&](const auto& d) { return d.first == name; })->second; };
         const Float64 minimum = getDimension(_T("Wmin")), maximum = getDimension(_T("Wmax"));
         pBridge->SetGirderSpacing(minimum);
         pBridge->SetGirderSpacing(maximum);
         CheckRefused(_T("PGS.Spacing.Girder"), [&] { pBridge->SetGirderSpacing(minimum - 0.01); });
         CheckRefused(_T("PGS.Spacing.Girder"), [&] { pBridge->SetGirderSpacing(maximum + 0.01); });
      }

      TEST_METHOD(DifferencesOfLibraryEntries_AreDescribedWithoutWindows)
      {
         // The text has units, which used to come from the program's main window
         DuctLibraryEntry entry, other;
         other.SetOD(entry.GetOD() + 0.01);
         std::vector<std::unique_ptr<PGS::Library::DifferenceItem>> differences;
         bool bMustRename = false;
         entry.Compare(other, differences, bMustRename, false, false);
         Assert::AreEqual(size_t(1), differences.size());
         CString item, oldValue, newValue;
         differences.front()->GetConflict(&item, &oldValue, &newValue);
         Assert::AreEqual(_T("OD"), item.GetString());
         Assert::IsTrue(0 < newValue.Find(_T(" in")), newValue); // US units, because a test has no program that has its own
         Assert::IsFalse(entry.IsEqual(other));
         Assert::IsTrue(entry.IsEqual(DuctLibraryEntry(entry)));
      }

      TEST_METHOD(ASegmentVariation_MustBeOneTheGirderCanHave)
      {
         // The girder of this bridge has a constant depth in the library
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const CSegmentKey key(0, 0, 0);
         Assert::ExpectException<PGS::XInput>([&] { pBridge->SetSegmentVariationType(key, pgsTypes::svtParabolic); });
         Assert::IsTrue(pgsTypes::svtNone == pBridge->GetPrecastSegmentData(key)->GetVariationType());

         pBridge->SetSegmentVariationParameters(key, pgsTypes::sztLeftPrismatic, 1.5, 1.6, 0.17);
         Float64 length, height, depth;
         pBridge->GetPrecastSegmentData(key)->GetVariationParameters(pgsTypes::sztLeftPrismatic, true, &length, &height, &depth);
         Assert::AreEqual(1.5, length);
         Assert::AreEqual(1.6, height);
         Assert::AreEqual(0.17, depth);
      }

      TEST_METHOD(EachBeam_ReportsWrongDimensions_AndConvertsToASpacingItHas)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs"); // the families need the program's components
         std::wstring failures;
         IndexType nConverted = 0, nNotConverted = 0;
         for (const auto& familyName : PGS::Library::BeamFamilyManager::GetBeamFamilyNames())
         {
            const auto pFamily = PGS::Library::BeamFamilyManager::GetBeamFamily(familyName);
            for (const auto& factoryName : pFamily->GetFactoryNames())
            {
               const std::_tstring name(factoryName);
               const auto pFactory = pFamily->CreateFactory(factoryName);
               PGS::Beams::BeamFactory::Dimensions dimensions;
               const auto& names = pFactory->GetDimensionNames();
               const auto& defaults = pFactory->GetDefaultDimensions();
               for (size_t i = 0; i < names.size(); i++) dimensions.emplace_back(names[i], defaults[i]);

               WBFL::System::ValidationReport report;
               pFactory->ValidateDimensions(dimensions, false, report);
               if (!report.IsEmpty()) failures += L"\nthe default dimensions of " + name + L": " + report.GetText();

               auto wrong = dimensions;
               for (auto& dimension : wrong) dimension.second = -1;
               report.Clear();
               pFactory->ValidateDimensions(wrong, false, report);
               // The dimensions of these two were never checked. Which of them can be zero is still an open question.
               const bool isChecked = name != _T("NU Decked Bulb Tee Girder") && name != _T("PCI Decked Bulb Tee Girder");
               if (isChecked && !report.HasErrors()) failures += L"\nno error for " + name;
               for (const auto& entry : report.GetEntries()) if (entry.Message.empty() || entry.Message.back() == 0) failures += L"\nmessage of " + name;

               for (const auto type : { pgsTypes::sbsUniform, pgsTypes::sbsGeneral, pgsTypes::sbsUniformAdjacent, pgsTypes::sbsGeneralAdjacent, pgsTypes::sbsConstantAdjacent })
               {
                  if (pFactory->IsSupportedBeamSpacing(type)) continue;
                  std::optional<PGS::Beams::BeamSpacing> converted;
                  try { converted = pFactory->ConvertBeamSpacing(dimensions, type, 2.0); }
                  catch (const WBFL::System::XBase&) { continue; } // an ATLASSERT for a type that never was one of this beam's
                  if (!converted) { nNotConverted++; continue; }
                  nConverted++;
                  if (!pFactory->IsSupportedBeamSpacing(converted->Type)) failures += L"\nspacing of " + name + L" from type " + std::to_wstring(type) + L" to " + std::to_wstring(converted->Type);
               }
            }
         }
         Logger::WriteMessage(std::format(L"converted {} not converted {}\n", nConverted, nNotConverted).c_str());
         Assert::IsTrue(failures.empty(), failures.c_str());
         Assert::IsTrue(0 < nConverted && 0 < nNotConverted);
      }

      TEST_METHOD(TheGirderFamily_CanBeChangedToEachFamily)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         auto& library = pLibrary->GetLibraryManager()->GetGirderLibrary();

         std::wstring failures;
         IndexType nChanged = 0, nRefused = 0;
         for (const auto& familyName : PGS::Library::BeamFamilyManager::GetBeamFamilyNames())
         {
            const auto pFamily = PGS::Library::BeamFamilyManager::GetBeamFamily(familyName);
            for (const auto& factoryName : pFamily->GetFactoryNames())
            {
               const std::_tstring entryName(factoryName);
               if (library.IsEntry(entryName.c_str())) continue;
               Assert::IsTrue(library.NewEntry(entryName.c_str()));
               {
                  const auto* pEntry = library.LookupEntry(entryName.c_str());
                  auto entry = *pEntry;
                  pEntry->Release();
                  entry.SetBeamFactory(pFamily->CreateFactory(factoryName));
                  library.UpdateEntry(entry, entryName.c_str());
               }

               const auto before = GetFile(session);
               try
               {
                  pBridge->SetGirderFamily(entryName.c_str());
                  nChanged++;

                  // Each choice is one that the new girder has
                  const auto* pDescription = pBridge->GetBridgeDescription();
                  const auto pFactory = pDescription->GetGirderLibraryEntry()->GetBeamFactory();
                  if (pFactory->GetGirderFamilyName() != pDescription->GetGirderFamilyName()) failures += L"\nfamily of " + entryName;
                  if (!pFactory->IsSupportedBeamSpacing(pDescription->GetGirderSpacingType())) failures += L"\nspacing of " + entryName;
                  if (!pFactory->IsSupportedGirderOrientation(pDescription->GetGirderOrientation())) failures += L"\norientation of " + entryName;
                  if (!pFactory->IsSupportedWorkPointLocation(pDescription->GetGirderSpacingType(), pDescription->GetWorkPointLocation())) failures += L"\nwork point of " + entryName;
                  if (session.GetTxnManager().CanUndo()) session.GetTxnManager().Undo(); // the first girder can be of the family that the bridge has
               }
               catch (const PGS::XInput& e)
               {
                  nRefused++;
                  if (e.GetUserMessage().empty()) failures += L"\nno message for " + entryName;
               }
               catch (const WBFL::System::XBase& e) { failures += L"\nwrong exception for " + entryName + L": " + e.GetErrorMessage(); }
               if (const auto difference = GetDifference(before, GetFile(session)); !difference.empty()) { failures += L"\n" + entryName + L" left " + difference; break; }
            }
         }
         Logger::WriteMessage(std::format(L"changed {} refused {}\n", nChanged, nRefused).c_str());
         Assert::IsTrue(failures.empty(), failures.c_str());
         Assert::IsTrue(5 < nChanged);
      }

      TEST_METHOD(TryOut_LeavesNothing)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pDescription);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge); // another agent, with a model of its own
         GET_IFACE2(session.GetBroker(), IProjectEdit, pEdit);
         const auto before = GetFile(session);
         const Float64 length = pBridge->GetLength();

         Float64 tried = 0;
         const auto change = [&] { pDescription->SetSpanLength(0, pDescription->GetSpan(0)->GetSpanLength() + 2); };
         pEdit->TryOut(change, [&] { tried = pBridge->GetLength(); });
         Assert::AreEqual(length + 2, tried, 1e-6);
         Assert::AreEqual(length, pBridge->GetLength(), 1e-6); // it has heard that the bridge is as before
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         // the calculation can fail
         Assert::ExpectException<PGS::XInput>([&] { pEdit->TryOut(change, [&] { pBridge->GetLength(); PGS_THROW_INPUT(InvalidValue, _T("Test")); }); });
         Assert::AreEqual(length, pBridge->GetLength(), 1e-6);
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));

         // and so can the change
         Assert::ExpectException<PGS::XInput>([&] { pEdit->TryOut([&] { pDescription->SetSpanLength(0, -1); }, [] { Assert::Fail(L"calculated with a wrong change"); }); });
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));

         // the project can be changed as before
         change();
         Assert::AreEqual(length + 2, pBridge->GetLength(), 1e-6);
      }

      TEST_METHOD(Design_WorksWithTimeStepLosses)
      {
         // The design tries gross section properties, which the user can't select with the time-step method
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         GET_IFACE2(session.GetBroker(), ISectionProperties, pSectProp);
         Assert::IsTrue(pSectProp->GetSectionPropertiesMode() == pgsTypes::spmTransformed);
         const auto before = GetFile(session);
         GET_IFACE2(session.GetBroker(), IArtifact, pArtifact);
         Assert::IsNotNull(pArtifact->CreateDesignArtifact(CGirderKey(0, 0), true, sodDefault, cdDesignForMinStrength, sdtLayoutStirrups));
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
      }

      TEST_METHOD(AnUnexpectedErrorInAnEdit_IsPutBack_UnlessAnAgentCantBeToldOfIt)
      {
         struct Listener : IBridgeDescriptionEventSink
         {
            bool bFail = false;
            HRESULT OnBridgeChanged(CBridgeChangedHint*) override { PRECONDITION(!bFail); return S_OK; }
            HRESULT OnGirderFamilyChanged() override { return S_OK; }
            HRESULT OnGirderChanged(const CGirderKey&, Uint32) override { return S_OK; }
            HRESULT OnLiveLoadChanged() override { return S_OK; }
            HRESULT OnLiveLoadNameChanged(LPCTSTR, LPCTSTR) override { return S_OK; }
            HRESULT OnConstructionLoadChanged() override { return S_OK; }
         };
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         const auto& pBroker = session.GetBroker();
         const auto pListener = std::make_shared<Listener>();
         const auto id = pBroker->RegisterEventSink<IBridgeDescriptionEventSink>(pListener);
         GET_IFACE2(pBroker, IBridgeDescription, pBridge);
         GET_IFACE2(pBroker, IProjectEdit, pEdit);
         const Float64 offset = pBridge->GetBridgeDescription()->GetAlignmentOffset();

         auto failingEdit = [&](bool bListenerFails) -> std::exception_ptr
         {
            try
            {
               auto edit = pEdit->Edit(_T("Failing edit"));
               pBridge->SetAlignmentOffset(offset + 1);
               pEdit->UpdateAgents(); // the listener hears of the new bridge, and has to hear that it is put back
               pListener->bFail = bListenerFails;
               PRECONDITION(offset != offset);
               edit.Commit();
            }
            catch (const WBFL::System::XProgrammingError&)
            {
               return std::current_exception();
            }
            return nullptr;
         };

         // The program can go on after this one
         Assert::IsTrue(WBFL::EAF::EditScope::WasPutBack(failingEdit(false)));
         Assert::AreEqual(offset, pBridge->GetBridgeDescription()->GetAlignmentOffset(), 1e-6);

         // Here the input is put back too, but the listener may still have results of the edit
         const auto ex = failingEdit(true);
         Assert::IsTrue(ex != nullptr);
         Assert::IsFalse(WBFL::EAF::EditScope::WasPutBack(ex));
         Assert::AreEqual(offset, pBridge->GetBridgeDescription()->GetAlignmentOffset(), 1e-6);

         pBroker->UnregisterEventSink<IBridgeDescriptionEventSink>(id);
      }

      TEST_METHOD(AnEvent_ReachesEveryListener_AlsoWhenOneFailsOrIsGone)
      {
         struct Listener : IBridgeDescriptionEventSink
         {
            int nBridge = 0;
            bool bFail = false;
            HRESULT OnBridgeChanged(CBridgeChangedHint*) override { nBridge++; if (bFail) throw std::runtime_error("test"); return S_OK; }
            HRESULT OnGirderFamilyChanged() override { return S_OK; }
            HRESULT OnGirderChanged(const CGirderKey&, Uint32) override { return S_OK; }
            HRESULT OnLiveLoadChanged() override { return S_OK; }
            HRESULT OnLiveLoadNameChanged(LPCTSTR, LPCTSTR) override { return S_OK; }
            HRESULT OnConstructionLoadChanged() override { return S_OK; }
         };
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         const auto& pBroker = session.GetBroker();
         auto pGone = std::make_shared<Listener>();
         const auto pFails = std::make_shared<Listener>();
         const auto pLast = std::make_shared<Listener>();
         const auto idGone = pBroker->RegisterEventSink<IBridgeDescriptionEventSink>(pGone);
         const auto idFails = pBroker->RegisterEventSink<IBridgeDescriptionEventSink>(pFails);
         const auto idLast = pBroker->RegisterEventSink<IBridgeDescriptionEventSink>(pLast);
         GET_IFACE2(pBroker, IBridgeDescription, pBridge);
         const Float64 offset = pBridge->GetBridgeDescription()->GetAlignmentOffset();

         pGone.reset(); // it didn't unregister
         pBridge->SetAlignmentOffset(offset + 1);
         Assert::AreEqual(1, pFails->nBridge);
         Assert::AreEqual(1, pLast->nBridge);

         // Nobody knows which results of the listener are old, so the program can't go on. The edit is kept, and can be saved
         pFails->bFail = true;
         Assert::ExpectException<WBFL::EAF::XShutDown>([&] { pBridge->SetAlignmentOffset(offset + 2); });
         Assert::AreEqual(2, pLast->nBridge);
         Assert::AreEqual(offset + 2, pBridge->GetBridgeDescription()->GetAlignmentOffset(), 1e-6);

         for (const auto id : { idGone, idFails, idLast }) pBroker->UnregisterEventSink<IBridgeDescriptionEventSink>(id);
      }

      TEST_METHOD(DiscardResults_TellsTheAgents_AndChangesNothing)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IProjectEdit, pEdit);
         const auto before = GetFile(session);
         const Float64 length = pBridge->GetLength();

         struct Sink : public IBridgeDescriptionEventSink
         {
            int nCalls = 0;
            HRESULT OnBridgeChanged(CBridgeChangedHint*) override { nCalls++; return S_OK; }
            HRESULT OnGirderFamilyChanged() override { return S_OK; }
            HRESULT OnGirderChanged(const CGirderKey&, Uint32) override { return S_OK; }
            HRESULT OnLiveLoadChanged() override { return S_OK; }
            HRESULT OnLiveLoadNameChanged(LPCTSTR, LPCTSTR) override { return S_OK; }
            HRESULT OnConstructionLoadChanged() override { return S_OK; }
         };
         auto pSink = std::make_shared<Sink>();
         const auto cookie = session.GetBroker()->RegisterEventSink<IBridgeDescriptionEventSink>(std::weak_ptr<IBridgeDescriptionEventSink>(pSink));

         Assert::IsTrue(pEdit->DiscardResults());
         Assert::AreEqual(1, pSink->nCalls);
         Assert::AreEqual(length, pBridge->GetLength(), 1e-6); // calculated again
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         {
            // the agents would calculate with input that is put back
            auto edit = pEdit->Edit(_T("Open"));
            Assert::IsFalse(pEdit->DiscardResults());
         }
         Assert::AreEqual(1, pSink->nCalls);
         session.GetBroker()->UnregisterEventSink<IBridgeDescriptionEventSink>(cookie);
      }

      TEST_METHOD(UpdateAgents_LetsTheAgentsCalculateInAnOpenEdit)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pDescription);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge); // another agent, with a model of its own
         GET_IFACE2(session.GetBroker(), IProjectEdit, pEdit);
         const auto before = GetFile(session);
         const Float64 length = pBridge->GetLength();
         const auto makeLonger = [&] { pDescription->SetSpanLength(0, pDescription->GetSpan(0)->GetSpanLength() + 2); };

         // not committed: nothing is left, and the agents know
         {
            auto edit = pEdit->Edit(_T("Longer"));
            for (int i = 1; i <= 2; i++)
            {
               makeLonger();
               pEdit->UpdateAgents();
               Assert::AreEqual(length + 2 * i, pBridge->GetLength(), 1e-6);
            }
         }
         Assert::AreEqual(length, pBridge->GetLength(), 1e-6);
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         // a bridge that can't be built is refused at once
         {
            auto edit = pEdit->Edit(_T("Wrong"));
            pDescription->SetGirderSpacing(0);
            Assert::ExpectException<PGS::XInput>([&] { pEdit->UpdateAgents(); });
         }
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));

         // committed: one step in the Undo list, also with changes after the last update
         {
            auto edit = pEdit->Edit(_T("Longer"));
            makeLonger();
            pEdit->UpdateAgents();
            makeLonger();
            edit.Commit();
         }
         Assert::AreEqual(length + 4, pBridge->GetLength(), 1e-6);
         session.GetTxnManager().Undo();
         Assert::IsFalse(session.GetTxnManager().CanUndo());
         Assert::AreEqual(length, pBridge->GetLength(), 1e-6);
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));

         Assert::ExpectException<WBFL::System::XProgrammingError>([&] { pEdit->UpdateAgents(); }); // no edit is open
      }

      // KDOT's hauling method doesn't use a truck, so a design doesn't choose one. The designer used to replace the truck of the project
      // with "Unknown", which isn't in the library: the design couldn't be copied to the bridge, and the truck was lost.
      TEST_METHOD(ADesignWithoutATruck_KeepsTheTruckOfTheProject)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"KdotHauling.pgs");
         GET_IFACE2(session.GetBroker(), ISegmentHauling, pHauling);
         GET_IFACE2(session.GetBroker(), IArtifact, pArtifacts);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pDescription);
         const CSegmentKey segmentKey(0, 0, 0);
         const std::wstring truck = pHauling->GetHaulTruck(segmentKey);
         Assert::IsFalse(truck.empty());

         const auto* pDesign = pArtifacts->CreateDesignArtifact(segmentKey, true, sodDefault, cdDesignForMinStrength, sdtNoDesign);
         const auto segment = pDesign->GetSegmentDesignArtifact(0)->GetSegmentData();
         Assert::AreEqual(truck, segment.HandlingData.HaulTruckName);

         pDescription->SetPrecastSegmentData(segmentKey, segment);
         Assert::AreEqual(truck, std::wstring(pHauling->GetHaulTruck(segmentKey)));
         Assert::IsTrue(*pDescription->GetPrecastSegmentData(segmentKey) == segment); // the bridge has the design
      }

      TEST_METHOD(TheRangeOfApplicability_CanBeIgnoredForAWhile)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), ILiveLoads, pLiveLoads);
         pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Enforce);
         session.GetTxnManager().Clear();
         {
            const CIgnoreRangeOfApplicability ignore(session.GetBroker());
            Assert::IsTrue(WBFL::LRFD::RangeOfApplicabilityAction::Ignore == pLiveLoads->GetRangeOfApplicabilityAction());
            const CIgnoreRangeOfApplicability again(session.GetBroker()); // does nothing
         }
         Assert::IsTrue(WBFL::LRFD::RangeOfApplicabilityAction::Enforce == pLiveLoads->GetRangeOfApplicabilityAction());
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::IgnoreUseLeverRule);
         session.GetTxnManager().Clear();
         {
            const CIgnoreRangeOfApplicability ignore(session.GetBroker());
            Assert::IsTrue(WBFL::LRFD::RangeOfApplicabilityAction::IgnoreUseLeverRule == pLiveLoads->GetRangeOfApplicabilityAction()); // as before
         }
         Assert::IsFalse(session.GetTxnManager().CanUndo());
      }

      TEST_METHOD(AnEventThatIsNeeded_CantBeRemoved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         MakeFirstEdit(session);
         const auto before = GetFile(session);
         Assert::ExpectException<PGS::XInput>([&] { pBridge->RemoveTimelineEvent(pBridge->GetSegmentErectionEventIndex(CSegmentKey(0, 0, 0))); });
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
      }

      TEST_METHOD(AnEventThatIsntNeeded_CanBeRemoved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const auto nEvents = pBridge->GetEventCount();
         CTimelineEvent event;
         event.SetDescription(_T("Nothing happens"));
         event.SetDay(pBridge->GetEventByIndex(nEvents - 1)->GetDay() + 10);
         const auto eventIdx = pBridge->AddTimelineEvent(event);
         Assert::AreEqual(nEvents + 1, pBridge->GetEventCount());
         pBridge->RemoveTimelineEvent(eventIdx);
         Assert::AreEqual(nEvents, pBridge->GetEventCount());
      }

      TEST_METHOD(PierLabels_FollowTheBridge)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const auto before = pgsPierLabel::GetPierLabel(0);
         pBridge->SetPierDisplaySettings(pgsTypes::desPier, pgsTypes::desPier, 7);
         Assert::AreEqual(std::_tstring(_T("7")), pgsPierLabel::GetPierLabel(0));
         session.GetTxnManager().Undo();
         Assert::AreEqual(before, pgsPierLabel::GetPierLabel(0));
      }

      TEST_METHOD(OnlyOneEvent_ControlsTheGeometry)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         const auto* pTimeline = pBridge->GetTimelineManager();
         const auto oldIdx = pTimeline->GetPrimaryGeometryControlEventIndex();
         const auto newIdx = oldIdx + 1 < pTimeline->GetEventCount() ? oldIdx + 1 : oldIdx - 1;
         pBridge->SetGeometryControlEventByIndex(newIdx, pgsTypes::gcaSpecCheckEvent); // in addition to the main one
         Assert::AreEqual(oldIdx, pTimeline->GetPrimaryGeometryControlEventIndex());
         Assert::AreEqual(newIdx, pTimeline->GetGeometryControlEventIndices(pgsTypes::gcaSpecCheckEvent).front());
      }

      TEST_METHOD(LibraryEntries_AreCountedOnce_AfterUndoAndRollback)
      {
         // An entry with too many uses can never be deleted; with too few, it can be deleted while the bridge uses it
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         const std::_tstring name = pBridge->GetBridgeDescription()->GetGirderName();
         const auto getUses = [&] { return pLibrary->GetGirderLibrary().GetEntryRefCount(name.c_str()); };
         const auto before = getUses();

         pBridge->SetGirderCount(pBridge->GetBridgeDescription()->GetGirderCount() + 1);
         Assert::IsTrue(before < getUses());
         session.GetTxnManager().Undo();
         Assert::AreEqual(before, getUses());

         auto bridge = GetBridge(session.GetBroker());
         bridge.SetGirderName(_T("There is no such girder"));
         Assert::ExpectException<PGS::XInput>([&] { pBridge->SetBridgeDescription(bridge); });
         Assert::AreEqual(before, getUses());
      }

      // The model has f'ci = 4.899 ksi at release after 1 day and f'c = 5.9 ksi. Its curve was fitted to them.
      TEST_METHOD(StrengthCurve_IsFittedAgain_IfTheCuringTimeChanges)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         const auto before = GetFile(session);
         Assert::AreEqual(1.0, GetConcrete(session).ACIFitAge); // the file doesn't have it

         SetCuringTime(session, 3);
         const auto& concrete = GetConcrete(session);
         Assert::AreEqual(3.0, concrete.ACIFitAge);
         Assert::AreEqual(0.6865, WBFL::Units::ConvertFromSysUnits(concrete.A, WBFL::Units::Measure::Day), 0.0010); // solved by hand from
         Assert::AreEqual(0.9755, concrete.B, 0.0001);                                                              // 4.899/5.9 = 3/(a + 3b), a + 28b = 28
         Assert::AreEqual(0.0, concrete.CEBFIPFitAge); // uses the table

         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
      }

      // The concrete is cast after the strands are stressed, so it can't be older at release than the time from stressing to release
      TEST_METHOD(CuringTime_IsNotMoreThanTheTimeFromStressingToRelease)
      {
         const auto rule = _T("PGS.Timeline.CuringTime");
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         const auto before = GetFile(session);
         CheckRefused(rule, [&] { SetCuringTime(session, 2, 3); }); // the strands are released after 2 days
         CheckRefused(rule, [&] { SetCuringTime(session, 2, 0); });
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
         SetCuringTime(session, 3, 3);
         SetCuringTime(session, 3, 2); // the concrete was cast a day after stressing
         Assert::IsFalse(session.GetDocument().Validate().Contains(rule));
      }

      TEST_METHOD(CuringTime_OfAnOldFile_IsAnErrorInTheReportAndTheFileOpens)
      {
         // The model is from before there were rules
         ChangedModel model(L"TimeStep.pgs", "<RelaxationTime>1</RelaxationTime><AgeAtRelease>1<", "<RelaxationTime>1</RelaxationTime><AgeAtRelease>2<");
         ProjectSession session(model.GetPath());
         Assert::IsTrue(session.GetDocument().Validate().Contains(_T("PGS.Timeline.CuringTime")));
      }

      TEST_METHOD(StrengthCurve_StaysIfTheUserTypedIt)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         ChangeConcrete(session, [](auto& concrete) { concrete.ACIFitAge = 0; });
         const auto concrete = GetConcrete(session);
         SetCuringTime(session, 3);
         Assert::IsTrue(concrete == GetConcrete(session));
      }

      TEST_METHOD(StrengthCurve_ThatCantBeFitted_IsAWarning)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         const auto rule = _T("PGS.Concrete.StrengthCurveFit");
         Assert::IsFalse(session.GetDocument().Validate().Contains(rule));
         const auto concrete = GetConcrete(session);
         SetCuringTime(session, 26); // 83% of f'c at 93% of 28 days: the curve would have to go up without end
         Assert::IsTrue(session.GetDocument().Validate().Contains(rule));
         Assert::IsTrue(concrete == GetConcrete(session));
         SetCuringTime(session, 3); // it can still be fitted afterwards
         Assert::IsFalse(session.GetDocument().Validate().Contains(rule));
         Assert::AreEqual(3.0, GetConcrete(session).ACIFitAge);
      }

      TEST_METHOD(StrengthCurve_OfAnOldFile_IsFittedAgainWhenItIsOpened)
      {
         ChangedModel model(L"TimeStep.pgs", "<RelaxationTime>1</RelaxationTime><AgeAtRelease>1<", "<RelaxationTime>3</RelaxationTime><AgeAtRelease>3<");
         ProjectSession session(model.GetPath());
         Assert::AreEqual(3.0, GetConcrete(session).ACIFitAge);
         Assert::AreEqual(1, CountStatusItems(session, L"The curves have been fitted again"));

         ProjectSession good(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         Assert::AreEqual(0, CountStatusItems(good, L"The curves have been fitted again"));
      }

      TEST_METHOD(StrengthCurve_OfClosureJointsAndDeck_IsFittedAgain)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         auto bridge = *pBridge->GetBridgeDescription();
         auto& closure = bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(0)->GetSegment(0)->GetClosureJoint(pgsTypes::metEnd)->GetConcrete();
         closure.FitStrengthCurve(7);
         auto& deck = bridge.GetDeckDescription()->Concrete;
         deck.bACIUserParameters = true; // the dialog can fit the curve of the deck, but a deck has no initial strength
         deck.A = closure.A;
         deck.B = closure.B;
         deck.ACIFitAge = closure.ACIFitAge;
         pBridge->SetBridgeDescription(bridge);

         auto timeline = *pBridge->GetTimelineManager();
         const auto closureIdx = timeline.GetCastClosureJointEventIndex(bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(0)->GetSegment(0)->GetClosureJoint(pgsTypes::metEnd));
         timeline.GetEventByIndex(closureIdx)->GetCastClosureJointActivity().SetTotalCuringDuration(5);
         timeline.GetEventByIndex(timeline.GetCastDeckEventIndex())->GetCastDeckActivity().SetTotalCuringDuration(4);
         pBridge->SetTimelineManager(timeline);

         const auto* pAfter = pBridge->GetBridgeDescription();
         Assert::AreEqual(5.0, pAfter->GetGirderGroup(GroupIndexType(0))->GetGirder(0)->GetSegment(0)->GetClosureJoint(pgsTypes::metEnd)->GetConcrete().ACIFitAge);
         Assert::AreEqual(4.0, pAfter->GetDeckDescription()->Concrete.ACIFitAge);
      }

      TEST_METHOD(StrengthCurve_FitAge_IsSaved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
         ChangeConcrete(session, [](auto& concrete) { concrete.FitStrengthCurve(1.5); });
         SetCuringTime(session, 2.5);
         const auto path = std::filesystem::temp_directory_path() / (L"FitAge" + std::to_wstring(::GetCurrentProcessId()) + L".pgs");
         session.GetDocument().Save(path);
         ProjectSession again(path);
         std::filesystem::remove(path);
         Assert::AreEqual(2.5, GetConcrete(again).ACIFitAge);
         Assert::AreEqual(2.5, GetConcrete(again).CEBFIPFitAge);
         Assert::IsTrue(GetConcrete(session) == GetConcrete(again));
      }

      TEST_METHOD(StrengthCurve_IsFittedToTheCuringTime_IfTheTimeStepMethodIsSelected)
      {
         ChangedModel model(L"SimpleSpan.pgs", "<XferTime>[^<]*<", "<XferTime>259200<"); // 3 days
         ProjectSession session(model.GetPath(), [](psgLibraryManager& library)
            {
               auto& specs = *library.GetSpecLibrary();
               specs.NewEntry(_T("Time step"));
               auto entry = *specs.LookupEntry(_T("Time step"));
               auto losses = entry.GetPrestressLossCriteria();
               losses.LossMethod = PrestressLossCriteria::LossMethodType::TIME_STEP;
               entry.SetPrestressLossCriteria(losses);
               auto properties = entry.GetSectionPropertiesCriteria();
               properties.SectionPropertyMode = pgsTypes::spmTransformed; // the time-step method needs them
               entry.SetSectionPropertiesCriteria(properties);
               specs.UpdateEntry(entry, _T("Time step"));
            });
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         pSpecification->SetSpecification(_T("Time step"));
         Assert::AreEqual(3.0, GetConcrete(session).ACIFitAge);
         Assert::AreEqual(3.0, GetConcrete(session).CEBFIPFitAge);
      }

      // The library entries are a part of the project's input: a change to one is a step in the Undo list, as any other change

      TEST_METHOD(AnOlderEdit_CanBeUndone_AfterAnEntryIsRenamed)
      {
         // The step of the older edit has the bridge with the entry's old name
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         session.GetTxnManager().Clear();
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         const auto original = GetFile(session);

         pBridge->SetSpanLength(0, pBridge->GetBridgeDescription()->GetSpan(0)->GetSpanLength() + 0.5);
         const auto longer = GetFile(session);

         const std::_tstring name(pBridge->GetGirder(CGirderKey(0, 0))->GetGirderName());
         Assert::IsTrue(pLibrary->GetGirderLibrary().RenameEntry(name.c_str(), _T("Renamed")));
         const auto renamed = GetFile(session);
         Assert::AreEqual(std::_tstring(_T("Renamed")), std::_tstring(pBridge->GetGirder(CGirderKey(0, 0))->GetGirderName()));
         Assert::AreEqual(std::_tstring(_T("Rename library entry ") + name), session.GetTxnManager().UndoName());

         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(longer, GetFile(session)));
         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         Assert::IsFalse(session.GetTxnManager().CanUndo());
         session.GetTxnManager().Redo();
         Assert::AreEqual(std::wstring(), GetDifference(longer, GetFile(session)));
         session.GetTxnManager().Redo();
         Assert::AreEqual(std::wstring(), GetDifference(renamed, GetFile(session)));
      }

      TEST_METHOD(EachUsedEntry_IsRenamedInTheProject_AndTheRenameIsUndone)
      {
         for (const auto* model : { L"TimeStep.pgs", L"SplicedGirder.spl" })
         {
            ProjectSession session(ProjectSession::GetModelFolder() / model);
            MakeFirstEdit(session);
            session.GetTxnManager().Clear();
            GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
            auto& libraries = *pLibrary->GetLibraryManager();
            {
               GET_IFACE2(session.GetBroker(), ILiveLoads, pLiveLoads); // so a live load entry is used too
               libraries.GetLiveLoadLibrary()->NewEntry(_T("Test truck"));
               auto names = pLiveLoads->GetLiveLoadNames(pgsTypes::lltDesign);
               names.push_back(_T("Test truck"));
               pLiveLoads->SetLiveLoadNames(pgsTypes::lltDesign, names);
               session.GetTxnManager().Clear();
            }

            const auto original = GetFile(session);
            IndexType nRenamed = 0;
            for (const auto& use : libraries.GetInUseLibraryEntries())
            {
               auto& library = *libraries.FindLibrary(use.LibName.c_str());
               const auto message = std::wstring(model) + L" " + use.LibName + L" " + use.EntryName;
               const auto* pEntry = library.FindEntry(use.EntryName.c_str());
               const auto nUses = pEntry->GetRefCount();
               Assert::IsTrue(library.RenameEntry(use.EntryName.c_str(), _T("Renamed")), message.c_str());
               const auto renamed = GetFile(session);
               // The name of the entry in the library, and at least one use of it. Other libraries can have an entry with the same name
               const auto count = [](const std::string& text, const std::string& value) { IndexType n = 0; for (auto i = text.find(value); i != std::string::npos; i = text.find(value, i + 1)) n++; return n; };
               Assert::IsTrue(3 <= count(renamed, ">Renamed<"), (message + L": the project doesn't have the new name").c_str()); // the key, the name and a use
               for (int i = 0; i < 2; i++)
               {
                  session.GetTxnManager().Undo();
                  Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)), message.c_str());
                  Assert::IsTrue(pEntry == library.FindEntry(use.EntryName.c_str()), message.c_str()); // others have pointers to it
                  Assert::AreEqual(nUses, pEntry->GetRefCount(), message.c_str());
                  session.GetTxnManager().Redo();
                  Assert::AreEqual(std::wstring(), GetDifference(renamed, GetFile(session)), message.c_str());
                  Assert::AreEqual(nUses, pEntry->GetRefCount(), message.c_str());
               }
               session.GetTxnManager().Undo();
               nRenamed++;
            }
            Assert::IsTrue(5 <= nRenamed); // girder, project criteria, rating criteria, traffic barrier, haul truck or duct, live load
         }
      }

      TEST_METHOD(AnEditedDuct_IsHeardOf)
      {
         // The project heard nothing of its ducts: the results stayed as they were, and a renamed duct wasn't found in the saved file
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         GET_IFACE2(session.GetBroker(), IGirderTendonGeometry, pTendons);
         const CGirderKey girderKey(0, 0);
         const auto name = pBridge->GetGirder(girderKey)->GetPostTensioning()->GetDuct(0)->Name;
         const auto diameter = pTendons->GetInsideDiameter(girderKey, 0);

         DuctLibraryEntry duct(*pLibrary->GetDuctEntry(name.c_str()));
         duct.SetID(1.1 * duct.GetID());
         duct.SetOD(1.1 * duct.GetOD());
         Assert::IsTrue(pLibrary->GetDuctLibrary()->UpdateEntry(duct, name.c_str()));
         Assert::AreEqual(1.1 * diameter, pTendons->GetInsideDiameter(girderKey, 0), 1e-9);
         session.GetTxnManager().Undo();
         Assert::AreEqual(diameter, pTendons->GetInsideDiameter(girderKey, 0), 1e-9);
      }

      TEST_METHOD(NewCopiedEditedAndDeletedEntries_AreUndone)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         session.GetTxnManager().Clear();
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         auto& library = pLibrary->GetConcreteLibrary();
         const auto original = GetFile(session);

         Assert::IsTrue(library.NewEntry(_T("New")));
         const auto* pNew = library.FindEntry(_T("New"));
         ConcreteLibraryEntry values;
         values.SetFc(12345678);
         Assert::IsTrue(library.UpdateEntry(values, _T("New")));
         Assert::IsTrue(library.CloneEntry(_T("New"), _T("Copy")));
         const auto complete = GetFile(session);
         Assert::IsTrue(WBFL::Library::ILibrary::EntryRemoveOutcome::Ok == library.RemoveEntry(_T("New")));
         const auto deleted = GetFile(session);

         auto& transactions = session.GetTxnManager();
         transactions.Undo();
         Assert::IsTrue(pNew == library.FindEntry(_T("New"))); // the same object is there again
         Assert::AreEqual(std::wstring(), GetDifference(complete, GetFile(session)));
         transactions.Undo();
         transactions.Undo();
         transactions.Undo();
         Assert::IsFalse(transactions.CanUndo());
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         while (transactions.CanRedo()) transactions.Redo();
         Assert::AreEqual(std::wstring(), GetDifference(deleted, GetFile(session)));
      }

      TEST_METHOD(AnEditOfAUsedEntry_IsUndoneWithWhatItChangedInTheProject)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         session.GetTxnManager().Clear();
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         GET_IFACE2(session.GetBroker(), IRatingSpecification, pRating);
         GET_IFACE2(session.GetBroker(), ISectionProperties, pProperties);
         const auto original = GetFile(session);
         const auto specName = pSpecification->GetSpecification();
         const auto mode = pProperties->GetSectionPropertiesMode();

         // the time-step method makes the analysis type "continuous", which is in the project
         pSpecification->SetAnalysisType(pgsTypes::Simple);
         const auto simple = GetFile(session);
         auto* pSpecs = pLibrary->GetSpecLibrary();
         SpecLibraryEntry spec(*pLibrary->GetSpecEntry(specName.c_str()));
         auto losses = spec.GetPrestressLossCriteria();
         losses.LossMethod = PrestressLossCriteria::LossMethodType::TIME_STEP;
         spec.SetPrestressLossCriteria(losses);
         auto properties = spec.GetSectionPropertiesCriteria();
         properties.SectionPropertyMode = mode == pgsTypes::spmGross ? pgsTypes::spmTransformed : pgsTypes::spmGross;
         spec.SetSectionPropertiesCriteria(properties);
         Assert::IsTrue(pSpecs->UpdateEntry(spec, specName.c_str()));
         Assert::IsTrue(pgsTypes::Continuous == pSpecification->GetAnalysisType());
         Assert::IsFalse(mode == pProperties->GetSectionPropertiesMode());

         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(simple, GetFile(session)));
         Assert::IsTrue(mode == pProperties->GetSectionPropertiesMode()); // the other agents have heard of it
         while (session.GetTxnManager().CanUndo()) session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));

         // The LRFD library has the edition of the MBE. It wasn't changed when the edition of the selected criteria was
         const auto ratingName = pRating->GetRatingSpecification();
         const auto edition = WBFL::LRFD::MBEManager::GetEdition();
         const auto other = edition == WBFL::LRFD::MBEManager::Edition::FirstEdition2008 ? WBFL::LRFD::MBEManager::Edition::SecondEdition2011 : WBFL::LRFD::MBEManager::Edition::FirstEdition2008;
         RatingLibraryEntry rating(*pLibrary->GetRatingEntry(ratingName.c_str()));
         rating.SetSpecificationVersion(other);
         Assert::IsTrue(pLibrary->GetRatingLibrary()->UpdateEntry(rating, ratingName.c_str()));
         Assert::IsTrue(other == WBFL::LRFD::MBEManager::GetEdition());
         session.GetTxnManager().Undo();
         Assert::IsTrue(edition == WBFL::LRFD::MBEManager::GetEdition());
      }

      TEST_METHOD(EachProjectHasItsOwnEditions)
      {
         using WBFL::LRFD::BDSManager;
         using WBFL::LRFD::MBEManager;
         auto getEditions = [] { return std::make_tuple(BDSManager::GetEdition(), BDSManager::GetUnits(), MBEManager::GetEdition()); };
         const auto old = std::make_tuple(BDSManager::Edition::ThirdEdition2004, BDSManager::Units::SI, MBEManager::Edition::FirstEdition2008);

         const auto withoutProject = getEditions();
         {
            ProjectSession first(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
            const auto ofModel = getEditions();
            Assert::IsTrue(BDSManager::Edition::SeventhEditionWith2016Interims == std::get<0>(ofModel));
            BDSManager::SetEdition(std::get<0>(old));
            BDSManager::SetUnits(std::get<1>(old));
            MBEManager::SetEdition(std::get<2>(old));
            {
               ProjectSession second(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
               Assert::IsTrue(ofModel == getEditions());
               first.GetBroker()->MakeCurrent();
               Assert::IsTrue(old == getEditions());
               second.GetBroker()->MakeCurrent();
               Assert::IsTrue(ofModel == getEditions());
            }
            Assert::IsTrue(old == getEditions());
         }
         Assert::IsTrue(withoutProject == getEditions()); // nothing is left for the next project or tool
      }

      TEST_METHOD(ChangesToEntries_InAnEditThatIsntCommitted_ArePutBack)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         session.GetTxnManager().Clear();
         GET_IFACE2(session.GetBroker(), IProjectEdit, pEdit);
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         auto& library = pLibrary->GetGirderLibrary();
         const std::_tstring name(pBridge->GetGirder(CGirderKey(0, 0))->GetGirderName());
         const auto original = GetFile(session);
         {
            auto edit = pEdit->Edit(_T("Not committed"));
            library.CloneEntry(name.c_str(), _T("Copy"));
            pBridge->SetGirderName(_T("Copy")); // the bridge uses an entry that is going to be taken out of the library
            library.RenameEntry(name.c_str(), _T("Renamed"));
         }
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         Assert::IsFalse(library.IsEntry(_T("Copy")));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         // the same in one step
         {
            auto edit = pEdit->Edit(_T("Use a copy"));
            library.CloneEntry(name.c_str(), _T("Copy"));
            pBridge->SetGirderName(_T("Copy"));
            edit.Commit();
         }
         const auto copied = GetFile(session);
         session.GetTxnManager().Undo();
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         session.GetTxnManager().Redo();
         Assert::AreEqual(std::wstring(), GetDifference(copied, GetFile(session)));
      }

      TEST_METHOD(SettingsOfTheProjectCriteria_ThatDontGoTogether_AreRefused)
      {
         using Edition = WBFL::LRFD::BDSManager::Edition;
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         session.GetTxnManager().Clear();
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         auto* pSpecs = pLibrary->GetSpecLibrary();
         const auto name = pSpecification->GetSpecification();
         const auto original = GetFile(session);

         const auto change = [&](Edition edition, pgsTypes::ShearCapacityMethod method, PrestressLossCriteria::LossMethodType loss, pgsTypes::SectionPropertyMode mode)
         {
            SpecLibraryEntry spec(*pLibrary->GetSpecEntry(name.c_str()));
            auto specification = spec.GetSpecificationCriteria();
            specification.bUseCurrentSpecification = false;
            specification.Edition = edition;
            spec.SetSpecificationCriteria(specification);
            auto shear = spec.GetShearCapacityCriteria();
            shear.CapacityMethod = method;
            spec.SetShearCapacityCriteria(shear);
            auto losses = spec.GetPrestressLossCriteria();
            losses.LossMethod = loss;
            spec.SetPrestressLossCriteria(losses);
            auto properties = spec.GetSectionPropertiesCriteria();
            properties.SectionPropertyMode = mode;
            spec.SetSectionPropertiesCriteria(properties);
            pSpecs->UpdateEntry(spec, name.c_str());
         };
         using Loss = PrestressLossCriteria::LossMethodType;

         Assert::ExpectException<PGS::XInput>([&] { change(Edition::EighthEdition2017, pgsTypes::scmVciVcw, Loss::AASHTO_REFINED, pgsTypes::spmGross); });
         Assert::ExpectException<PGS::XInput>([&] { change(Edition::NinthEdition2020, pgsTypes::scmBTEquations, Loss::TIME_STEP, pgsTypes::spmGross); });
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         Assert::IsFalse(session.GetTxnManager().CanUndo());

         // both settings are changed in one edit, so the order doesn't matter
         change(Edition::SeventhEdition2014, pgsTypes::scmVciVcw, Loss::AASHTO_REFINED, pgsTypes::spmGross);
         change(Edition::NinthEdition2020, pgsTypes::scmBTEquations, Loss::TIME_STEP, pgsTypes::spmTransformed);

         // an entry that isn't used isn't checked until it is selected
         pSpecs->CloneEntry(name.c_str(), _T("Other"));
         SpecLibraryEntry other(*pLibrary->GetSpecEntry(_T("Other")));
         auto properties = other.GetSectionPropertiesCriteria();
         properties.SectionPropertyMode = pgsTypes::spmGross;
         other.SetSectionPropertiesCriteria(properties);
         Assert::IsTrue(pSpecs->UpdateEntry(other, _T("Other")));
         Assert::ExpectException<PGS::XInput>([&] { pSpecification->SetSpecification(_T("Other")); });
         Assert::AreEqual(name, pSpecification->GetSpecification());
      }

      TEST_METHOD(ALoad_CanBeRedone_AfterTheTimelineIsMadeAgain)
      {
         // Other project criteria make another timeline. The Redo made it again with other IDs, and the event of the load wasn't found
         class SelectCriteria : public WBFL::EAF::Transaction
         {
         public:
            SelectCriteria(std::shared_ptr<WBFL::EAF::Broker> pBroker, std::_tstring name) : m_pBroker(pBroker), m_Name(name) {}
            void Execute() override { Select(m_Name, m_OldName); }
            void Undo() override { std::_tstring name; Select(m_OldName, name); }
            std::unique_ptr<WBFL::EAF::Transaction> CreateClone() const override { return std::make_unique<SelectCriteria>(m_pBroker, m_Name); }
            std::_tstring Name() const override { return _T("Select criteria"); }
            bool IsUndoable() const override { return true; }
         private:
            void Select(const std::_tstring name, std::_tstring& oldName)
            {
               GET_IFACE2(m_pBroker, ISpecification, pSpecification);
               oldName = pSpecification->GetSpecification();
               pSpecification->SetSpecification(name);
            }
            std::shared_ptr<WBFL::EAF::Broker> m_pBroker;
            std::_tstring m_Name, m_OldName;
         };

         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         auto& mgr = session.GetTxnManager();
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
         auto* pSpecs = pLibrary->GetLibraryManager()->GetSpecLibrary();
         pSpecs->CloneEntry(pSpecification->GetSpecification().c_str(), _T("Other"));
         SpecLibraryEntry other(*pLibrary->GetSpecEntry(_T("Other")));
         auto creep = other.GetCreepCriteria();
         creep.CreepDuration2Max += WBFL::Units::ConvertToSysUnits(30., WBFL::Units::Measure::Day);
         other.SetCreepCriteria(creep);
         Assert::IsTrue(pSpecs->UpdateEntry(other, _T("Other")));
         MakeFirstEdit(session);

         const auto original = GetFile(session);
         const auto eventID = pBridge->GetTimelineManager()->GetRailingSystemLoadEventID();
         const auto day = pBridge->GetTimelineManager()->GetEventByID(pBridge->GetTimelineManager()->GetLiveLoadEventID())->GetDay();
         mgr.Execute(std::make_unique<SelectCriteria>(session.GetBroker(), _T("Other")));
         Assert::AreNotEqual(day, pBridge->GetTimelineManager()->GetEventByID(pBridge->GetTimelineManager()->GetLiveLoadEventID())->GetDay()); // else this tests nothing
         Assert::IsTrue(eventID == pBridge->GetTimelineManager()->GetRailingSystemLoadEventID()); // the event is still the same one

         for (const auto& change : Changes)
         {
            if (std::wstring(change.Name) == L"point load") change.Make(session.GetBroker());
         }
         const auto changed = GetFile(session);
         Assert::AreEqual((IndexType)2, (IndexType)mgr.GetTxnCount());
         mgr.Undo();
         mgr.Undo();
         Assert::AreEqual(std::wstring(), GetDifference(original, GetFile(session)));
         mgr.Redo();
         mgr.Redo();
         Assert::AreEqual(std::wstring(), GetDifference(changed, GetFile(session)));
      }

      TEST_METHOD(ADiaphragmSize_CanBeComputed)
      {
         for (const auto* model : { L"SimpleSpan.pgs", L"SplicedGirder.spl" })
         {
            ProjectSession session(ProjectSession::GetModelFolder() / model);
            auto pBroker = session.GetBroker();
            GET_IFACE2(pBroker, IBridgeDescription, pBridgeDesc);
            constexpr auto loadType = ConnectionLibraryEntry::DiaphragmLoadType::DontApply;

            // -0.5 is in files of old versions
            for (Float64 size : { -1.0, -0.5 })
            {
               pBridgeDesc->SetPierDiaphragmData(0, pgsTypes::Ahead, 1.11, 0.33, loadType, 0);
               pBridgeDesc->SetPierDiaphragmData(0, pgsTypes::Ahead, size, size, loadType, 0);
               Assert::AreEqual(-1.0, pBridgeDesc->GetPier(0)->GetDiaphragmHeight(pgsTypes::Ahead), model);
               Assert::AreEqual(-1.0, pBridgeDesc->GetPier(0)->GetDiaphragmWidth(pgsTypes::Ahead), model);
            }
         }
      }

      // A copy of a pier always has continuous segments. The segments of the bridge must stay connected as they are
      TEST_METHOD(ACopyOfAPier_DoesntChangeTheConnectionOfTheSegments)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         auto pBroker = session.GetBroker();
         GET_IFACE2(pBroker, IBridgeDescription, pBridgeDesc);
         const auto castClosureEventIdx = pBridgeDesc->GetTimelineManager()->GetCastClosureJointEventIndex(pBridgeDesc->GetTemporarySupport(0)->GetClosureJoint(0));
         for (auto connection : { pgsTypes::psctContinuousSegment, pgsTypes::psctContinousClosureJoint, pgsTypes::psctIntegralClosureJoint })
         {
            auto bridge = *pBridgeDesc->GetBridgeDescription();
            for (PierIndexType pierIdx = 0; pierIdx < bridge.GetPierCount(); pierIdx++)
            {
               if (bridge.GetPier(pierIdx)->IsInteriorPier()) bridge.GetPier(pierIdx)->SetSegmentConnectionType(connection, castClosureEventIdx);
            }
            pBridgeDesc->SetBridgeDescription(bridge);

            for (PierIndexType pierIdx = 0; pierIdx < pBridgeDesc->GetPierCount(); pierIdx++)
            {
               const auto* pPier = pBridgeDesc->GetPier(pierIdx);
               const auto getType = [](const CPierData2* p) { return p->IsInteriorPier() ? p->GetSegmentConnectionType() : pgsTypes::psctContinuousSegment; };
               const auto type = getType(pPier);
               const bool bHasClosure = pPier->IsInteriorPier() && pPier->GetClosureJoint(0) != nullptr;
               CPierData2 copy(*pPier);
               copy.SetXBeamWidth(copy.GetXBeamWidth() + 0.1);
               pBridgeDesc->SetPierByIndex(pierIdx, copy);

               pPier = pBridgeDesc->GetPier(pierIdx);
               Assert::AreEqual(copy.GetXBeamWidth(), pPier->GetXBeamWidth());
               Assert::IsTrue(type == getType(pPier));
               Assert::AreEqual(bHasClosure, pPier->IsInteriorPier() && pPier->GetClosureJoint(0) != nullptr);
            }
         }
      }

      // The segment dialog stores the height of the segment, also if the segment doesn't have a variation
      TEST_METHOD(SegmentVariationThatIsntUsed_IsNotADifference)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         auto pBroker = session.GetBroker();
         GET_IFACE2(pBroker, IBridgeDescription, pBridgeDesc);
         auto bridge1 = *pBridgeDesc->GetBridgeDescription();
         auto bridge2 = bridge1;
         auto* pSegment1 = bridge1.GetSegment(CSegmentKey(0, 0, 0));
         auto* pSegment2 = bridge2.GetSegment(CSegmentKey(0, 0, 0));
         pSegment1->SetVariationType(pgsTypes::svtNone);
         pSegment2->SetVariationType(pgsTypes::svtNone);
         pSegment2->SetVariationParameters(pgsTypes::sztLeftPrismatic, 1.1, 2.2, 0.3);
         Assert::IsTrue(*pSegment1 == *pSegment2);

         pSegment1->SetVariationType(pgsTypes::svtLinear);
         pSegment2->SetVariationType(pgsTypes::svtLinear);
         Assert::IsFalse(*pSegment1 == *pSegment2);
      }

      TEST_METHOD(SplicedGirders_NeedTimeStepLosses)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         const auto name = pSpecification->GetSpecification();
         SpecLibraryEntry spec(*pLibrary->GetSpecEntry(name.c_str()));
         auto losses = spec.GetPrestressLossCriteria();
         losses.LossMethod = PrestressLossCriteria::LossMethodType::AASHTO_REFINED;
         spec.SetPrestressLossCriteria(losses);
         Assert::ExpectException<PGS::XInput>([&] { pLibrary->GetSpecLibrary()->UpdateEntry(spec, name.c_str()); });
      }

      TEST_METHOD(ShearMethods_AreThoseOfTheEdition)
      {
         using Edition = WBFL::LRFD::BDSManager::Edition;
         using Methods = std::vector<pgsTypes::ShearCapacityMethod>;
         Assert::IsTrue(Methods{ pgsTypes::scmBTTables } == ShearCapacityCriteria::GetAvailableMethods(Edition::SecondEdition1998));
         Assert::IsTrue(Methods{ pgsTypes::scmBTTables, pgsTypes::scmWSDOT2001 } == ShearCapacityCriteria::GetAvailableMethods(Edition::ThirdEdition2004));
         Assert::IsTrue(Methods{ pgsTypes::scmBTTables, pgsTypes::scmVciVcw, pgsTypes::scmWSDOT2001, pgsTypes::scmWSDOT2007 } == ShearCapacityCriteria::GetAvailableMethods(Edition::FourthEdition2007));
         Assert::IsTrue(Methods{ pgsTypes::scmBTEquations, pgsTypes::scmVciVcw, pgsTypes::scmBTTables, pgsTypes::scmWSDOT2001 } == ShearCapacityCriteria::GetAvailableMethods(Edition::FourthEditionWith2008Interims));
         Assert::IsTrue(Methods{ pgsTypes::scmBTEquations, pgsTypes::scmBTTables, pgsTypes::scmWSDOT2001 } == ShearCapacityCriteria::GetAvailableMethods(Edition::EighthEdition2017));

         const auto replacement = ShearCapacityCriteria::GetReplacementMethod;
         Assert::IsTrue(pgsTypes::scmVciVcw == replacement(pgsTypes::scmVciVcw, Edition::SeventhEdition2014));
         Assert::IsTrue(pgsTypes::scmBTEquations == replacement(pgsTypes::scmVciVcw, Edition::EighthEdition2017));
         Assert::IsTrue(pgsTypes::scmBTTables == replacement(pgsTypes::scmVciVcw, Edition::ThirdEdition2004));
         Assert::IsTrue(pgsTypes::scmWSDOT2001 == replacement(pgsTypes::scmWSDOT2007, Edition::ThirdEdition2004));
         Assert::IsTrue(pgsTypes::scmBTTables == replacement(pgsTypes::scmWSDOT2007, Edition::SecondEdition1998));
         Assert::IsTrue(pgsTypes::scmBTEquations == replacement(pgsTypes::scmWSDOT2007, Edition::NinthEdition2020));
      }

      TEST_METHOD(ADesignWithOtherProjectCriteria_DoesntEditTheProject)
      {
         // With transformed section properties, the design is made with a copy of the criteria that has gross properties
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         MakeFirstEdit(session);
         GET_IFACE2(session.GetBroker(), ILibrary, pLibrary);
         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         GET_IFACE2(session.GetBroker(), IArtifact, pArtifacts);
         const auto name = pSpecification->GetSpecification();
         SpecLibraryEntry spec(*pLibrary->GetSpecEntry(name.c_str()));
         auto properties = spec.GetSectionPropertiesCriteria();
         properties.SectionPropertyMode = pgsTypes::spmTransformed;
         spec.SetSectionPropertiesCriteria(properties);
         pLibrary->GetSpecLibrary()->UpdateEntry(spec, name.c_str());
         session.GetTxnManager().Clear();
         const auto before = GetFile(session);
         const auto nEntries = pLibrary->GetSpecLibrary()->GetCount();

         const auto* pDesign = pArtifacts->CreateDesignArtifact(CGirderKey(0, 0), true, sodDefault, cdDesignForMinStrength, sdtNoDesign);
         const auto notes = pDesign->GetSegmentDesignArtifact(0)->GetDesignNotes();
         Assert::IsTrue(std::find(notes.begin(), notes.end(), pgsSegmentDesignArtifact::dnTransformedSectionsSetToGross) != notes.end());

         Assert::IsFalse(session.GetTxnManager().CanUndo()); // each design added two steps
         Assert::AreEqual(nEntries, pLibrary->GetSpecLibrary()->GetCount());
         Assert::AreEqual(name, pSpecification->GetSpecification());
         Assert::AreEqual(std::wstring(), GetDifference(before, GetFile(session)));
      }

      TEST_METHOD(DifferentSpirals_AreEqualToThemselves)
      {
         // The exit spiral was compared with the entry spiral
         const CompoundCurveData curve{ 100, 0.2, 5000, 10, 20, false };
         Assert::IsTrue(curve == curve);
         auto other = curve;
         other.ExitSpiral = 10;
         Assert::IsFalse(curve == other);
      }

      TEST_METHOD(ANewBridge_UsesTheSameGirderEverywhere)
      {
         Assert::IsTrue(CBridgeDescription2().UseSameGirderForEntireBridge()); // it wasn't initialized
      }
   };
}

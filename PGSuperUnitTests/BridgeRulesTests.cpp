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

#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include <psgLib/BridgeDescription2.h>
#include <psgLib/PierData2.h>
#include <psgLib/SpanData2.h>
#include <psgLib/BearingData2.h>
#include <psgLib/PTData.h>
#include <psgLib/TimelineManager.h>
#include <psgLib/DeckDescription2.h>
#include <psgLib/LoadManager.h>
#include <psgLib/LongitudinalRebarData.h>
#include <psgLib/ShearData.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace PGSuperUnitTests
{
   // CBridgeDescription2::Validate, with a bridge that has two spans
   TEST_CLASS(BridgeRulesTests)
   {
   public:
      TEST_METHOD(NewBridge_HasNoProblems)
      {
         Check(_T(""), [](auto&) {});
      }

      TEST_METHOD(SpanLength_IsMoreThanZero)
      {
         Check(_T("PGS.Span.Length"), [](auto& bridge) { bridge.GetPier(0)->SetStation(bridge.GetPier(1)->GetStation()); });
      }

      TEST_METHOD(EndDistance_FromThePierIsNotMoreThanTheBearingOffset)
      {
         using enum ConnectionLibraryEntry::EndDistanceMeasurementType;
         auto connection = [](Float64 endDistance, auto measure) { return [=](auto& bridge) {
            bridge.GetPier(0)->SetBearingOffset(pgsTypes::Ahead, 0.5, ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier);
            bridge.GetPier(0)->SetGirderEndDistance(pgsTypes::Ahead, endDistance, measure);
         }; };
         Check(_T(""), connection(0.5, FromPierNormalToPier));
         Check(_T("PGS.Pier.EndDistance"), connection(0.6, FromPierNormalToPier));
         Check(_T("PGS.Pier.EndDistance"), connection(0.6, FromPierAlongGirder));
         Check(_T(""), connection(0.6, FromBearingNormalToPier)); // a cantilever
      }

      // The girders of a group are continuous over its piers, so there are no girder ends
      TEST_METHOD(EndDistance_IsNotCheckedWhereItIsNotUsed)
      {
         CBridgeDescription2 bridge;
         bridge.CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
         bridge.AppendSpan(nullptr, nullptr, false, INVALID_INDEX);
         bridge.GetPier(1)->SetGirderEndDistance(pgsTypes::Ahead, 100.0, ConnectionLibraryEntry::EndDistanceMeasurementType::FromPierNormalToPier);
         WBFL::System::ValidationReport report;
         bridge.Validate(false, report);
         Assert::AreEqual(_T(""), Rules(report).c_str());
      }

      TEST_METHOD(DiaphragmLocation_IsZeroOrMoreIfItIsUsed)
      {
         auto location = [](auto type) { return [=](auto& bridge) {
            bridge.GetPier(1)->SetDiaphragmLoadType(pgsTypes::Back, type);
            bridge.GetPier(1)->SetDiaphragmLoadLocation(pgsTypes::Back, -1.0);
         }; };
         Check(_T("PGS.Pier.DiaphragmLocation"), location(ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation));
         Check(_T(""), location(ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtBearingCenterline));
      }

      TEST_METHOD(SegmentProblems_AreReportedWithTheBridge)
      {
         Check(_T("PGS.Concrete.WeightDensity"), [](auto& bridge) { bridge.GetGirderGroup(GroupIndexType(1))->GetGirder(0)->GetSegment(0)->Material.Concrete.WeightDensity = 0; });
      }

      // The same error in another segment has another message
      TEST_METHOD(Problems_SayWhereTheyAre)
      {
         auto report = Validate([](auto& bridge) { bridge.GetGirderGroup(GroupIndexType(1))->GetGirder(0)->GetSegment(0)->Material.Concrete.WeightDensity = 0; });
         const auto entry = GetFirst(report);
         Assert::AreEqual(_T("Span 2, Girder A: The unit weight of concrete for dead load must be greater than zero."), entry.Message.c_str());
         Assert::AreEqual(_T("group"), entry.Context[0].Name.c_str());
         Assert::AreEqual(_T("1"), entry.Context[0].Value.c_str());

         report = Validate([](auto& bridge) { bridge.GetPier(1)->SetDiaphragmLoadType(pgsTypes::Back, ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation); bridge.GetPier(1)->SetDiaphragmLoadLocation(pgsTypes::Back, -1.0); });
         Assert::AreEqual(size_t(0), GetFirst(report).Message.find(_T("Pier 2: ")));
      }

      TEST_METHOD(Bearings_HaveNoNegativeDimensions)
      {
         CheckBearing(_T(""), [](auto&) {});
         CheckBearing(_T("PGS.Bearing.Length"), [](auto& b) { b.Length = -1; });
         CheckBearing(_T("PGS.Bearing.Width"), [](auto& b) { b.Shape = bsRectangular; b.Width = -1; });
         CheckBearing(_T(""), [](auto& b) { b.Shape = bsRound; b.Width = -1; }); // it has a diameter, the length
         CheckBearing(_T("PGS.Bearing.Spacing"), [](auto& b) { b.BearingCount = 2; b.Spacing = -1; });
         CheckBearing(_T(""), [](auto& b) { b.BearingCount = 1; b.Spacing = -1; });
         CheckBearing(_T("PGS.Bearing.Height"), [](auto& b) { b.Height = -1; });
         CheckBearing(_T("PGS.Bearing.RecessHeight"), [](auto& b) { b.RecessHeight = -1; });
         CheckBearing(_T("PGS.Bearing.RecessLength"), [](auto& b) { b.RecessLength = -1; });
         CheckBearing(_T("PGS.Bearing.SolePlateHeight"), [](auto& b) { b.SolePlateHeight = -1; });
         CheckBearing(_T("PGS.Bearing.Count"), [](auto& b) { b.BearingCount = 0; });
         CheckBearing(_T("PGS.Bearing.Count"), [](auto& b) { b.BearingCount = MAX_BEARING_CNT + 1; b.Spacing = 0; });
      }

      TEST_METHOD(BearingLayers_AreCheckedInADetailedDefinition)
      {
         auto layers = [](BearingDefinitionType type) { return [=](auto& b) { b.DefinitionType = type; b.ElastomerThickness = -1; b.CoverThickness = -1; b.ShimThickness = -1; }; };
         CheckBearing(_T("PGS.Bearing.ElastomerThickness PGS.Bearing.CoverThickness PGS.Bearing.ShimThickness"), layers(btDetailed));
         CheckBearing(_T(""), layers(btBasic));
      }

      // a girder that is 20 long
      TEST_METHOD(LinearDuct_HasItsPointsInOrderOnTheGirder)
      {
         using Duct = CLinearDuctGeometry;
         CheckDuct(_T(""), Duct::AlongGirder, { { 0, 1 }, { -0.5, 1 }, { 20, 1 } }); // less than zero is a fraction of the length
         CheckDuct(_T("PGS.Duct.PointOrder"), Duct::AlongGirder, { { 0, 1 }, { 12, 1 }, { -0.5, 1 } });
         CheckDuct(_T("PGS.Duct.PointOnGirder"), Duct::AlongGirder, { { 0, 1 }, { 20.1, 1 } });
         CheckDuct(_T(""), Duct::AlongGirder, { { 0, 1 }, { 20.0005, 1 } }); // less than a millimeter
         CheckDuct(_T(""), Duct::FromPrevious, { { 0, 1 }, { 12, 1 }, { 8, 1 } });
         CheckDuct(_T("PGS.Duct.PointOnGirder"), Duct::FromPrevious, { { 0, 1 }, { 12, 1 }, { 8.1, 1 } });
         CheckDuct(_T("PGS.Duct.Offset"), Duct::AlongGirder, { { 0, 0 }, { 20, 1 } });
      }

      TEST_METHOD(ParabolicDuct_HasItsLowPointsAwayFromTheHighPoints)
      {
         auto check = [](LPCTSTR expected, auto change)
         {
            CBridgeDescription2 bridge;
            bridge.CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
            bridge.AppendSpan(nullptr, nullptr, false, INVALID_INDEX);
            CDuctData duct(bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(0));
            duct.DuctGeometryType = CDuctGeometry::Parabolic;
            duct.ParabolicDuctGeometry.SetRange(0, 2);
            change(duct.ParabolicDuctGeometry);
            WBFL::System::ValidationReport report;
            duct.Validate(20.0, report);
            Assert::AreEqual(expected, Rules(report).c_str());
         };
         const auto bottom = CDuctGeometry::BottomGirder;
         check(_T(""), [](auto&) {});
         check(_T("PGS.Duct.Offset"), [=](auto& d) { d.SetStartPoint(0, 0, 0, bottom); });
         check(_T("PGS.Duct.Offset"), [=](auto& d) { d.SetEndPoint(2, 0, 0, bottom); });
         check(_T("PGS.Duct.Offset"), [=](auto& d) { d.SetLowPoint(1, -0.5, 0, bottom); });
         check(_T("PGS.Duct.AtHighPoint"), [=](auto& d) { d.SetLowPoint(1, -1.0, 1, bottom); });
         check(_T("PGS.Duct.LowPointLocation"), [=](auto& d) { d.SetLowPoint(0, 0, 1, bottom); });
         check(_T("PGS.Duct.Offset"), [=](auto& d) { d.SetHighPoint(1, -0.1, 0, bottom, -0.1); });
         check(_T("PGS.Duct.AtHighPoint"), [=](auto& d) { d.SetHighPoint(1, -1.0, 1, bottom, -0.1); });
         check(_T("PGS.Duct.AtHighPoint"), [=](auto& d) { d.SetHighPoint(1, -0.1, 1, bottom, -1.0); });
      }

      // Each code of the timeline is one rule, and its message has text
      TEST_METHOD(Timeline_ReportsEachProblem)
      {
         const auto report = Validate([](auto&) {});
         Assert::IsTrue(report.Contains(_T("PGS.Timeline.ErectSegmentsActivity")));
         for (const auto& entry : report.GetEntries())
         {
            Assert::IsFalse(entry.Message.empty());
            Assert::IsTrue(entry.Message.find_last_of(_T(" :\n")) != entry.Message.size() - 1, entry.Message.c_str()); // a list isn't empty
         }
         const auto segments = report.FindEntries(_T("PGS.Timeline.ErectSegmentsActivity")).front().Message;
         Assert::IsTrue(segments.find(_T("Span 2, Girder A")) != std::_tstring::npos, segments.c_str());
         Assert::IsFalse(CTimelineManager().GetErrorMessage(TLM_CAST_LONGITUDINAL_JOINT_ACTIVITY_REQUIRED).empty());
      }

      // Segments are erected in the first two of three events
      TEST_METHOD(LastErectionEvent_IsTheLastOneWithSegments)
      {
         CTimelineManager timeline;
         for (int day = 0; day < 3; day++)
         {
            CTimelineEvent event;
            event.SetDay(10 * day);
            if (day < 2) event.GetErectSegmentsActivity().AddSegment(day);
            EventIndexType eventIdx;
            timeline.AddTimelineEvent(event, false, &eventIdx);
         }
         Assert::AreEqual((EventIndexType)0, timeline.GetFirstSegmentErectionEventIndex());
         Assert::AreEqual((EventIndexType)1, timeline.GetLastSegmentErectionEventIndex());
         Assert::AreEqual((EventIndexType)INVALID_INDEX, CTimelineManager().GetLastSegmentErectionEventIndex());
      }

      TEST_METHOD(Deck_HasADepthAndAStrength)
      {
         CheckDeck(_T(""), [](auto&) {});
         CheckDeck(_T("PGS.Deck.Depth PGS.Deck.SacrificialDepthLessThanDepth"), [](auto& deck) { deck.GrossDepth = 0; });
         CheckDeck(_T("PGS.Concrete.Fc"), [](auto& deck) { deck.Concrete.Fc = 0; });
         CheckDeck(_T(""), [](auto& deck) { deck.Concrete.bHasInitial = true; deck.Concrete.Fci = 2 * deck.Concrete.Fc; }); // a deck has no initial strength
         CheckDeck(_T("PGS.Deck.PanelDepth"), [](auto& deck) { deck.SetDeckType(pgsTypes::sdtCompositeSIP); deck.PanelDepth = 0; });
         CheckDeck(_T(""), [](auto& deck) { deck.PanelDepth = 0; }); // it has no panels
         CheckDeck(_T(""), [](auto& deck) { deck.SetDeckType(pgsTypes::sdtNone); deck.GrossDepth = 0; deck.Concrete.Fc = 0; deck.DeckRebarData.TopLumpSum = -1; });
      }

      TEST_METHOD(SacrificialDepth_IsPartOfTheDeck)
      {
         CheckDeck(_T(""), [](auto& deck) { deck.SacrificialDepth = 0.9 * deck.GrossDepth; });
         CheckDeck(_T("PGS.Deck.SacrificialDepthLessThanDepth"), [](auto& deck) { deck.SacrificialDepth = deck.GrossDepth; });
         CheckDeck(_T(""), [](auto& deck) { deck.SetDeckType(pgsTypes::sdtCompositeSIP); deck.PanelDepth = 0.1; deck.SacrificialDepth = deck.GrossDepth; });
         CheckDeck(_T("PGS.Deck.SacrificialDepth"), [](auto& deck) { deck.WearingSurface = pgsTypes::wstSacrificialDepth; deck.SacrificialDepth = -0.01; });
      }

      TEST_METHOD(Overlay_IsCheckedAsItIsEntered)
      {
         auto overlay = [](bool isDepth, Float64 depth, Float64 density, Float64 weight, auto type) { return [=](auto& deck) {
            deck.WearingSurface = type; deck.bInputAsDepthAndDensity = isDepth; deck.OverlayDepth = depth; deck.OverlayDensity = density; deck.OverlayWeight = weight; }; };
         CheckDeck(_T("PGS.Deck.OverlayDepth"), overlay(true, -1, 0, 0, pgsTypes::wstOverlay));
         CheckDeck(_T("PGS.Deck.OverlayDensity"), overlay(true, 0, -1, 0, pgsTypes::wstFutureOverlay));
         CheckDeck(_T(""), overlay(true, 0, 0, -1, pgsTypes::wstOverlay));
         CheckDeck(_T("PGS.Deck.OverlayWeight"), overlay(false, -1, -1, -1, pgsTypes::wstOverlay));
         CheckDeck(_T(""), overlay(false, -1, -1, -1, pgsTypes::wstSacrificialDepth));
      }

      TEST_METHOD(DeckEdge_GoesUpStationAndHasAWidth)
      {
         auto edge = [](std::vector<std::array<Float64, 3>> points) { return [=](auto& deck) {
            deck.DeckEdgePoints.clear();
            for (const auto& [station, left, right] : points) { CDeckPoint point; point.Station = station; point.LeftEdge = left; point.RightEdge = right; deck.DeckEdgePoints.push_back(point); } }; };
         CheckDeck(_T(""), edge({ {0, 5, 5}, {10, -2, 7} })); // the second one is entirely to the right of the alignment
         CheckDeck(_T("PGS.Deck.EdgePointOrder"), edge({ {10, 5, 5}, {0, 5, 5} }));
         CheckDeck(_T("PGS.Deck.EdgePointWidth"), edge({ {0, -5, 5} }));
      }

      TEST_METHOD(DeckBars_HaveASpacing)
      {
         using WBFL::Materials::Rebar;
         CheckDeck(_T("PGS.DeckRebar.Spacing"), [](auto& deck) { deck.DeckRebarData.TopRebarSize = Rebar::Size::bs5; deck.DeckRebarData.TopSpacing = 0; });
         CheckDeck(_T(""), [](auto& deck) { deck.DeckRebarData.TopRebarSize = Rebar::Size::bsNone; deck.DeckRebarData.TopSpacing = 0; });
         CheckDeck(_T("PGS.DeckRebar.LumpSum"), [](auto& deck) { deck.DeckRebarData.BottomLumpSum = -1; });
         auto bars = [](Float64 spacing, Float64 left, Float64 right) { return [=](auto& deck) {
            CDeckRebarData::NegMomentRebarData data{}; data.RebarSize = Rebar::Size::bs5; data.Spacing = spacing; data.LeftCutoff = left; data.RightCutoff = right; deck.DeckRebarData.NegMomentRebar.push_back(data); }; };
         CheckDeck(_T(""), bars(0.3, 1, 1));
         CheckDeck(_T("PGS.DeckRebar.Spacing"), bars(0, 1, 1));
         CheckDeck(_T("PGS.DeckRebar.Cutoff PGS.DeckRebar.Cutoff"), bars(0.3, -1, -1));
      }

      TEST_METHOD(StirrupZones_HaveALengthAndASpacing)
      {
         using WBFL::Materials::Rebar;
         auto zones = [](std::vector<std::pair<Float64, Float64>> values, Rebar::Size size = Rebar::Size::bs4) { return [=](auto& shear) {
            shear.ShearZones.clear();
            for (const auto& [length, spacing] : values) { CShearZoneData2 zone; zone.VertBarSize = size; zone.ZoneLength = length; zone.BarSpacing = spacing; shear.ShearZones.push_back(zone); } }; };
         CheckStirrups(_T(""), zones({ {1, 0.2}, {0, 0.3} })); // the length of the last one isn't used
         CheckStirrups(_T(""), zones({ {0.0635, 0.063503}, {0, 0.3} })); // the same length, entered in feet and in inches
         CheckStirrups(_T("PGS.Stirrups.SpacingInZone"), zones({ {0.1, 0.2}, {0, 0.3} }));
         CheckStirrups(_T("PGS.Stirrups.Spacing"), zones({ {1, 0.2}, {0, 0} }));
         CheckStirrups(_T("PGS.Stirrups.ZoneLength"), zones({ {0, 0.2}, {0, 0.3} }, Rebar::Size::bsNone));
         CheckStirrups(_T(""), zones({ {1, 0}, {0, 0} }, Rebar::Size::bsNone));
      }

      TEST_METHOD(BarsAtTheGirderEnds_AreCheckedIfThereAreAny)
      {
         using WBFL::Materials::Rebar;
         auto splitting = [](Rebar::Size size, Float64 length, Float64 spacing) { return [=](auto& shear) { shear.SplittingBarSize = size; shear.SplittingZoneLength = length; shear.SplittingBarSpacing = spacing; }; };
         CheckStirrups(_T(""), splitting(Rebar::Size::bs4, 1, 0.1));
         CheckStirrups(_T("PGS.Stirrups.EndZoneLength"), splitting(Rebar::Size::bs4, 0, 0));
         CheckStirrups(_T("PGS.Stirrups.SpacingInEndZone"), splitting(Rebar::Size::bs4, 0.1, 1));
         CheckStirrups(_T(""), splitting(Rebar::Size::bsNone, 0, 1));
         CheckStirrups(_T("PGS.Stirrups.EndZoneSpacing"), [](auto& shear) { shear.ConfinementBarSize = Rebar::Size::bs4; shear.ConfinementZoneLength = 1; shear.ConfinementBarSpacing = -1; });
         CheckStirrups(_T("PGS.Stirrups.SplittingBars"), [](auto& shear) { shear.nSplittingBars = -1; });
      }

      TEST_METHOD(LongitudinalBars_AreCheckedAsTheirLayoutUsesThem)
      {
         using WBFL::Materials::Rebar;
         using Row = CLongitudinalRebarData::RebarRow;
         auto check = [](LPCTSTR expected, pgsTypes::RebarLayoutType layout, auto change)
         {
            Row row;
            row.BarSize = Rebar::Size::bs5; row.NumberOfBars = 2; row.Cover = 0.05; row.BarSpacing = 0.1; row.BarLayout = layout;
            change(row);
            CLongitudinalRebarData bars;
            bars.RebarRows.push_back(row);
            WBFL::System::ValidationReport report;
            bars.Validate(report);
            Assert::AreEqual(expected, Rules(report).c_str());
         };
         check(_T(""), pgsTypes::blFullLength, [](Row& row) { row.BarLength = 0; row.DistFromEnd = -1; }); // they aren't used
         check(_T(""), pgsTypes::blFromLeft, [](Row& row) { row.BarLength = 3; });
         check(_T("PGS.LongitudinalRebar.Length"), pgsTypes::blFromLeft, [](Row&) {});
         check(_T("PGS.LongitudinalRebar.Length"), pgsTypes::blMidGirderLength, [](Row& row) { row.DistFromEnd = -1; });
         check(_T("PGS.LongitudinalRebar.DistanceFromEnd"), pgsTypes::blMidGirderEnds, [](Row& row) { row.DistFromEnd = -1; });
         check(_T("PGS.LongitudinalRebar.DistanceFromEnd"), pgsTypes::blFromRight, [](Row& row) { row.BarLength = 3; row.DistFromEnd = -1; });
         check(_T("PGS.LongitudinalRebar.Cover"), pgsTypes::blFullLength, [](Row& row) { row.Cover = -0.1; });
         check(_T("PGS.LongitudinalRebar.Spacing"), pgsTypes::blFullLength, [](Row& row) { row.BarSpacing = -0.1; });
         check(_T("PGS.LongitudinalRebar.Count"), pgsTypes::blFullLength, [](Row& row) { row.NumberOfBars = INVALID_INDEX; });
         check(_T(""), pgsTypes::blFromLeft, [](Row& row) { row.BarSize = Rebar::Size::bsNone; }); // no bars
      }

      TEST_METHOD(LongitudinalBars_ArePartOfTheSegment)
      {
         CPrecastSegmentData segment;
         CLongitudinalRebarData::RebarRow row;
         row.BarSize = WBFL::Materials::Rebar::Size::bs5; row.NumberOfBars = 2; row.Cover = -1;
         segment.LongitudinalRebarData.RebarRows = { row };
         WBFL::System::ValidationReport report;
         segment.Validate(false, report);
         Assert::IsTrue(report.Contains(_T("PGS.LongitudinalRebar.Cover")));
      }

      TEST_METHOD(Loads_AreOnTheSpan)
      {
         auto point = [](Float64 location, bool isFraction) { CPointLoadData load; load.m_Location = location; load.m_Fractional = isFraction; return load; };
         CheckLoad(_T(""), point(1, true));
         CheckLoad(_T("PGS.Load.FractionalLocation"), point(1.1, true));
         CheckLoad(_T(""), point(1.1, false));
         CheckLoad(_T("PGS.Load.Location"), point(-1, false));

         auto distributed = [](auto type, Float64 start, Float64 end, bool isFraction) { CDistributedLoadData load; load.m_Type = type; load.m_StartLocation = start; load.m_EndLocation = end; load.m_Fractional = isFraction; return load; };
         CheckLoad(_T(""), distributed(UserLoads::Trapezoidal, 0, 1, true));
         CheckLoad(_T("PGS.Load.StartBeforeEnd"), distributed(UserLoads::Trapezoidal, 0.5, 0.5, true));
         CheckLoad(_T("PGS.Load.FractionalLocation"), distributed(UserLoads::Trapezoidal, 0.5, 2, true));
         CheckLoad(_T("PGS.Load.Location"), distributed(UserLoads::Trapezoidal, -1, 2, false));
         CheckLoad(_T(""), distributed(UserLoads::Uniform, 0.5, 0.5, true)); // on the entire span
      }

      TEST_METHOD(LiveLoads_AreInTheEventWithLiveLoad)
      {
         CTimelineManager timeline;
         EventIndexType idx;
         for (int day = 0; day < 2; day++)
         {
            CTimelineEvent event;
            event.SetDay(10 * day);
            if (day == 1) event.GetApplyLoadActivity().ApplyLiveLoad(true);
            timeline.AddTimelineEvent(event, false, &idx);
         }
         auto getRules = [&](EventIndexType eventIdx, auto loadCase)
         {
            CLoadManager loads;
            loads.SetTimelineManager(&timeline);
            CPointLoadData load; load.m_LoadCase = loadCase; load.m_Location = 0; load.m_Fractional = true;
            loads.AddPointLoad(timeline.GetEventByIndex(eventIdx)->GetID(), load);
            WBFL::System::ValidationReport report;
            loads.Validate(report);
            Assert::IsFalse(report.HasErrors());
            return Rules(report);
         };
         Assert::AreEqual(_T("PGS.Load.LiveLoadEvent"), getRules(0, UserLoads::LL_IM).c_str());
         Assert::AreEqual(_T(""), getRules(0, UserLoads::DC).c_str());
         Assert::AreEqual(_T(""), getRules(1, UserLoads::LL_IM).c_str());
      }

   private:
      template <class F> static void CheckDeck(LPCTSTR expected, F change)
      {
         Check(expected, [&](auto& bridge)
         {
            auto& deck = *bridge.GetDeckDescription();
            deck.SetDeckType(pgsTypes::sdtCompositeCIP);
            deck.GrossDepth = 0.2;
            deck.SacrificialDepth = 0.01;
            deck.WearingSurface = pgsTypes::wstSacrificialDepth;
            change(deck);
         });
      }

      template <class F> static void CheckStirrups(LPCTSTR expected, F change)
      {
         CShearData2 shear;
         change(shear);
         WBFL::System::ValidationReport report;
         shear.Validate(report);
         Assert::AreEqual(expected, Rules(report).c_str());
      }

      template <class T> static void CheckLoad(LPCTSTR expected, const T& load)
      {
         WBFL::System::ValidationReport report;
         load.Validate(report);
         Assert::AreEqual(expected, Rules(report).c_str());
      }

      template <class F> static void CheckBearing(LPCTSTR expected, F change)
      {
         CBearingData2 bearing;
         change(bearing);
         WBFL::System::ValidationReport report;
         bearing.Validate(report);
         Assert::AreEqual(expected, Rules(report).c_str());
      }

      static void CheckDuct(LPCTSTR expected, CLinearDuctGeometry::MeasurementType type, const std::vector<std::pair<Float64, Float64>>& points)
      {
         CDuctData duct;
         duct.DuctGeometryType = CDuctGeometry::Linear;
         duct.LinearDuctGeometry.Clear();
         duct.LinearDuctGeometry.SetMeasurementType(type);
         for (const auto& [location, offset] : points) duct.LinearDuctGeometry.AddPoint(location, offset, CDuctGeometry::BottomGirder);
         WBFL::System::ValidationReport report;
         duct.Validate(20.0, report);
         Assert::AreEqual(expected, Rules(report).c_str());
      }

      // The rules that are broken, in one text. These bridges have no timeline, so its rules are left out.
      static std::_tstring Rules(const WBFL::System::ValidationReport& report)
      {
         std::_tstring rules;
         for (const auto& entry : report.GetEntries())
         {
            if (!entry.Rule.starts_with(_T("PGS.Timeline"))) rules += (rules.empty() ? _T("") : _T(" ")) + entry.Rule;
         }
         return rules;
      }

      static WBFL::System::ValidationEntry GetFirst(const WBFL::System::ValidationReport& report)
      {
         for (const auto& entry : report.GetEntries()) if (!entry.Rule.starts_with(_T("PGS.Timeline"))) return entry;
         Assert::Fail(_T("nothing was found"));
      }

      template <class F> static WBFL::System::ValidationReport Validate(F change)
      {
         CBridgeDescription2 bridge;
         bridge.CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
         bridge.AppendSpan(nullptr, nullptr, true, INVALID_INDEX);
         change(bridge);

         WBFL::System::ValidationReport report;
         bridge.Validate(false, report);
         return report;
      }

      template <class F> static void Check(LPCTSTR expected, F change)
      {
         const auto report = Validate(change);
         Assert::AreEqual(expected, Rules(report).c_str());
      }
   };
}

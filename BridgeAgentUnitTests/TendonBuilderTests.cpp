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

// Tests of the post-tensioning tendons (BridgeAgent\TendonBuilder.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <TendonBuilder.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/DuctLibraryEntry.h>
#include <PsgLib/GirderGroupData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/TimelineManager.h>
#include <LRFD/StrandPool.h>
#include <ThreeGirderBridge.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   // The girder is 4 deep. It is 50 long for each span, and its ends are 1 from the bearings.
   TEST_CLASS(TendonBuilderTests)
   {
      class Layout : public CTendonBuilder::IGirderLayout
      {
      public:
         explicit Layout(SpanIndexType nSpans) : m_SpanCount(nSpans) {}
         Float64 GetGirderLength() const override { return 50.0 * m_SpanCount; }
         std::pair<SpanIndexType, SpanIndexType> GetSpans() const override { return { 0, m_SpanCount - 1 }; }
         Float64 GetSpanLength(SpanIndexType) const override { return m_SpanCount == 1 ? 48.0 : 49.0; }
         Float64 GetEndDistance(SegmentIndexType, pgsTypes::MemberEndType) const override { return 1.0; }
         Float64 GetBearingOffset(SegmentIndexType, pgsTypes::MemberEndType) const override { return 0.0; }
         std::pair<SegmentIndexType, SegmentIndexType> GetSegmentsAtPier(PierIndexType) const override { return { INVALID_INDEX, INVALID_INDEX }; }

      private:
         SpanIndexType m_SpanCount;
      };

      struct Problem { std::_tstring Message; bool IsError; };

      // A bridge with one girder group, and the model of its first girder
      struct Girder
      {
         explicit Girder(SpanIndexType nSpans) : m_Layout(nSpans), m_Member(0)
         {
            EventIndexType eventIdx;
            m_Bridge.GetTimelineManager()->AddTimelineEvent(CTimelineEvent(), false, &eventIdx); // the tendons are stressed in this event
            m_Bridge.CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
            for (SpanIndexType i = 1; i < nSpans; i++) m_Bridge.AppendSpan(nullptr, nullptr, false, INVALID_INDEX);
            m_Member.AddSegment(std::make_unique<PrismaticSegment>(SegmentLayout{ 50.0 * nSpans, 0.0, 0.0 }, Fixture::OneFlange(), Fixture::Concrete()));
            m_LibraryEntry.SetOD(0.4);
            m_LibraryEntry.SetID(0.3);
            m_LibraryEntry.SetNominalDiameter(0.35);
         }

         CSplicedGirderData& GetInput() { return *m_Bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(0); }

         static const WBFL::Materials::PsStrand* GetStrand()
         {
            using Strand = WBFL::Materials::PsStrand;
            return WBFL::LRFD::StrandPool::GetInstance()->GetStrand(Strand::Grade::Gr1860, Strand::Type::LowRelaxation, Strand::Coating::None, Strand::Size::D1524);
         }

         CDuctData& AddDuct(CDuctGeometry::GeometryType type)
         {
            CDuctData duct;
            auto& input = *GetInput().GetPostTensioning();
            input.AddDuct(duct, 0);
            input.pStrand = GetStrand();
            auto& added = *input.GetDuct(input.GetDuctCount() - 1);
            added.pDuctLibEntry = &m_LibraryEntry;
            added.nStrands = 5;
            added.DuctGeometryType = type;
            added.LinearDuctGeometry.Clear();
            return added;
         }

         CTendonBuilder CreateBuilder(std::vector<Problem>* pProblems = nullptr)
         {
            CTendonBuilder builder(m_Layout, GetInput(), m_Member, { [](DuctIndexType tendonIdx) { return 10 + tendonIdx; }, [](SegmentIndexType) { return IntervalIndexType(3); } });
            if (pProblems) builder.SetReportProblem([pProblems](const std::_tstring& message, bool isError) { pProblems->push_back({ message, isError }); });
            return builder;
         }

         Layout m_Layout;
         CBridgeDescription2 m_Bridge;
         SuperstructureMember m_Member;
         DuctLibraryEntry m_LibraryEntry;
      };

      static void CheckElevation(Float64 expected, const Tendon& tendon, Float64 Z)
      {
         Assert::AreEqual(expected, tendon.GetPosition(Z).Y(), 1.0e-6);
      }

   public:
      TEST_METHOD(StraightDuctThroughPointsAlongTheGirder)
      {
         Girder girder(1);
         auto& duct = girder.AddDuct(CDuctGeometry::Linear);
         duct.JackingEnd = pgsTypes::jeEnd;
         duct.LinearDuctGeometry.SetMeasurementType(CLinearDuctGeometry::AlongGirder);
         duct.LinearDuctGeometry.AddPoint(0.0, 1.0, CDuctGeometry::TopGirder);
         duct.LinearDuctGeometry.AddPoint(-0.4, 0.5, CDuctGeometry::BottomGirder); // a fraction of the length
         duct.LinearDuctGeometry.AddPoint(50.0, 1.5, CDuctGeometry::TopGirder);
         const auto tendons = girder.CreateBuilder().CreateGirderTendons();
         Assert::IsTrue(tendons.size() == 1);
         const auto& tendon = *tendons.front();
         CheckElevation(-1.0, tendon, 0.0);
         CheckElevation(-2.25, tendon, 10.0);
         CheckElevation(-3.5, tendon, 20.0);
         CheckElevation(-2.5, tendon, 35.0);
         Assert::AreEqual(0.4, tendon.GetDuct().OutsideDiameter);
         Assert::AreEqual(0.3, tendon.GetDuct().InsideDiameter);
         Assert::AreEqual(0.35, tendon.GetDuct().NominalDiameter);
         Assert::IsTrue(tendon.GetStrandCount() == 5);
         Assert::IsTrue(tendon.GetJackingEnd() == Tendon::JackingEnd::Right);
         Assert::IsTrue(tendon.GetStrand()->GetInstallationStage() == 11); // grouted after it is stressed
      }

      TEST_METHOD(StraightDuctThroughPointsFromThePreviousPoint)
      {
         Girder girder(1);
         auto& geometry = girder.AddDuct(CDuctGeometry::Linear).LinearDuctGeometry;
         geometry.SetMeasurementType(CLinearDuctGeometry::FromPrevious);
         geometry.AddPoint(5.0, 1.0, CDuctGeometry::TopGirder);
         geometry.AddPoint(20.0, 3.0, CDuctGeometry::TopGirder);
         geometry.AddPoint(0.0, 2.0, CDuctGeometry::TopGirder); // at the same location, ignored
         geometry.AddPoint(10.0, 1.0, CDuctGeometry::TopGirder);
         const auto tendons = girder.CreateBuilder().CreateGirderTendons();
         CheckElevation(-3.0, *tendons.front(), 25.0);
         CheckElevation(-2.0, *tendons.front(), 30.0);
         Assert::AreEqual(35.0, tendons.front()->GetEnd().Z(), 1.0e-9);
      }

      TEST_METHOD(PointBeyondTheEndIsIgnoredWithAWarning)
      {
         Girder girder(1);
         auto& geometry = girder.AddDuct(CDuctGeometry::Linear).LinearDuctGeometry;
         geometry.SetMeasurementType(CLinearDuctGeometry::AlongGirder);
         geometry.AddPoint(0.0, 1.0, CDuctGeometry::TopGirder);
         geometry.AddPoint(40.0, 1.0, CDuctGeometry::TopGirder);
         geometry.AddPoint(60.0, 1.0, CDuctGeometry::TopGirder);
         std::vector<Problem> problems;
         const auto tendons = girder.CreateBuilder(&problems).CreateGirderTendons();
         Assert::AreEqual(40.0, tendons.front()->GetEnd().Z(), 1.0e-9);
         Assert::IsTrue(problems.size() == 1);
         Assert::IsFalse(problems.front().IsError);
         Assert::AreEqual(_T("Duct 1: Point 3 is beyond the end of the girder. This point has been ignored. Correct duct definition."), problems.front().Message.c_str());
         Assert::IsTrue(girder.CreateBuilder().CreateGirderTendons().size() == 1); // nobody has to listen
      }

      TEST_METHOD(ParabolicDuctInOneSpan)
      {
         Girder girder(1);
         auto& geometry = girder.AddDuct(CDuctGeometry::Parabolic).ParabolicDuctGeometry;
         geometry.SetStartPoint(0, 0.0, 1.0, CDuctGeometry::TopGirder);
         geometry.SetLowPoint(0, -0.5, 0.5, CDuctGeometry::BottomGirder);
         geometry.SetEndPoint(1, 0.0, 1.5, CDuctGeometry::TopGirder);
         const auto tendons = girder.CreateBuilder().CreateGirderTendons();
         const auto& tendon = *tendons.front();
         CheckElevation(-1.0, tendon, 0.0);
         CheckElevation(-3.5 + 2.5 / 4, tendon, 12.5);
         CheckElevation(-3.5, tendon, 25.0);
         CheckElevation(-3.5 + 2.0 / 4, tendon, 37.5);
         CheckElevation(-1.5, tendon, 50.0);
      }

      // The low points are 20 from the ends of the girder. The inflection points are 3 from the pier, a tenth of the distance to the low points.
      TEST_METHOD(ParabolicDuctOverAPier)
      {
         Girder girder(2);
         auto& geometry = girder.AddDuct(CDuctGeometry::Parabolic).ParabolicDuctGeometry;
         geometry.SetStartPoint(0, 0.0, 1.0, CDuctGeometry::TopGirder);
         geometry.SetLowPoint(0, -0.4, 0.5, CDuctGeometry::BottomGirder);
         geometry.SetHighPoint(1, -0.1, 0.5, CDuctGeometry::TopGirder, -0.1);
         geometry.SetLowPoint(1, -0.4, 0.5, CDuctGeometry::BottomGirder);
         geometry.SetEndPoint(2, 0.0, 1.0, CDuctGeometry::TopGirder);
         const auto tendons = girder.CreateBuilder().CreateGirderTendons();
         const auto& tendon = *tendons.front();
         Assert::IsTrue(tendon.GetSegments().size() == 6);
         for (const auto& [Z, Y] : { std::pair(0.0, -1.0), std::pair(20.0, -3.5), std::pair(47.0, -0.8), std::pair(50.0, -0.5), std::pair(53.0, -0.8), std::pair(80.0, -3.5), std::pair(100.0, -1.0) })
            CheckElevation(Y, tendon, Z);
         // there is no kink at the inflection points
         const auto slope = [&](Float64 Z) { return (tendon.GetPosition(Z + 0.001).Y() - tendon.GetPosition(Z - 0.001).Y()) / 0.002; };
         Assert::AreEqual(slope(46.99), slope(47.01), 0.002);
         Assert::AreEqual(0.2, slope(47.0), 0.002);
      }

      TEST_METHOD(ImpossibleParabolaStopsThePath)
      {
         Girder girder(1);
         auto& geometry = girder.AddDuct(CDuctGeometry::Parabolic).ParabolicDuctGeometry;
         geometry.SetLowPoint(0, 0.0, 0.5, CDuctGeometry::BottomGirder); // right at the start
         std::vector<Problem> problems;
         const auto tendons = girder.CreateBuilder(&problems).CreateGirderTendons();
         Assert::IsTrue(tendons.front()->GetSegments().empty());
         Assert::IsTrue(problems.size() == 1);
         Assert::IsTrue(problems.front().IsError);
         Assert::AreEqual(_T("Span 1, Duct 1: Start to Low segment is invalid. Correct duct definition."), problems.front().Message.c_str());
      }

      TEST_METHOD(TendonsOfASegment)
      {
         Girder girder(1);
         auto& segment = *girder.GetInput().GetSegment(0);
         segment.Tendons.m_pStrand = Girder::GetStrand();
         for (const auto type : { CSegmentDuctData::Linear, CSegmentDuctData::Parabolic })
         {
            CSegmentDuctData duct;
            segment.Tendons.AddDuct(duct);
            auto& added = *segment.Tendons.GetDuct(segment.Tendons.GetDuctCount() - 1);
            added.pDuctLibEntry = &girder.m_LibraryEntry;
            added.nStrands = 3;
            added.DuctGeometryType = type;
            added.JackingEnd = type == CSegmentDuctData::Linear ? pgsTypes::jeStart : pgsTypes::jeBoth;
            added.DuctPoint = { std::pair(1.0, pgsTypes::TopFace), std::pair(0.5, pgsTypes::BottomFace), std::pair(1.0, pgsTypes::BottomFace) };
         }
         const auto tendons = girder.CreateBuilder().CreateSegmentTendons(segment);
         Assert::IsTrue(tendons.size() == 2);
         CheckElevation(-2.0, *tendons[0], 25.0); // from -1 to -3
         CheckElevation(-3.5, *tendons[1], 25.0);
         CheckElevation(-3.5 + 2.5 / 4, *tendons[1], 12.5);
         CheckElevation(-3.0, *tendons[1], 50.0);
         Assert::IsTrue(tendons[0]->GetJackingEnd() == Tendon::JackingEnd::Left);
         Assert::IsTrue(tendons[1]->GetJackingEnd() == Tendon::JackingEnd::Both);
         Assert::IsTrue(tendons[0]->GetStrand()->GetInstallationStage() == 4);
      }
   };
}

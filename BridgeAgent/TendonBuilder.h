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

#include <GenericBridgeModel/SuperstructureMember.h>
#include <PsgLib/PTData.h>
#include <functional>

class CPrecastSegmentData;
class CSplicedGirderData;

/// @brief Creates the post-tensioning tendons of a girder from the bridge description
///
/// There is a tendon in each web for each duct in the input. The tendons of the first duct come first.
class CTendonBuilder
{
public:
   /// @brief Receives a problem with the input of the ducts. The message doesn't name the girder. It isn't an error if the path of the duct is still complete.
   using ReportProblem = std::function<void(const std::_tstring& message, bool isError)>;

   /// @brief The lengths along a girder that the ducts are located with
   class IGirderLayout
   {
   public:
      virtual ~IGirderLayout() = default;
      virtual Float64 GetGirderLength() const = 0;

      /// @brief The first and the last span of the girder
      virtual std::pair<SpanIndexType, SpanIndexType> GetSpans() const = 0;
      virtual Float64 GetSpanLength(SpanIndexType spanIdx) const = 0;

      /// @brief From the bearing to the end of a segment
      virtual Float64 GetEndDistance(SegmentIndexType segIdx, pgsTypes::MemberEndType end) const = 0;

      /// @brief From the pier to the bearing
      virtual Float64 GetBearingOffset(SegmentIndexType segIdx, pgsTypes::MemberEndType end) const = 0;

      /// @brief The segments before and after a pier. INVALID_INDEX if there isn't one.
      virtual std::pair<SegmentIndexType, SegmentIndexType> GetSegmentsAtPier(PierIndexType pierIdx) const = 0;
   };

   /// @brief When the tendons are stressed. They work together with the girder in the interval after it, when they are grouted.
   struct StressingIntervals
   {
      std::function<IntervalIndexType(DuctIndexType tendonIdx)> GirderTendon; ///< by the index of the tendon, not of the duct in the input
      std::function<IntervalIndexType(SegmentIndexType segIdx)> SegmentTendons;
   };

   /// @param layout the lengths along the girder. It must exist as long as this object.
   /// @param girder the input. It must exist as long as this object.
   /// @param member the girder in the bridge model. It must exist as long as this object.
   CTendonBuilder(const IGirderLayout& layout, const CSplicedGirderData& girder, const WBFL::GenericBridge::SuperstructureMember& member, StressingIntervals intervals);

   void SetReportProblem(ReportProblem report);

   /// @brief The tendons that go through the segments of the girder. The path stops where the input isn't valid.
   std::vector<std::shared_ptr<const WBFL::GenericBridge::Tendon>> CreateGirderTendons() const;

   /// @brief The tendons that are only in a segment
   std::vector<std::shared_ptr<const WBFL::GenericBridge::Tendon>> CreateSegmentTendons(const CPrecastSegmentData& segment) const;

private:
   using TendonPtr = std::shared_ptr<const WBFL::GenericBridge::Tendon>;

   /// The path of a duct in elevation. It is the same in all webs.
   struct PathPoint { Float64 Z; Float64 Y; };
   enum class PieceType { Line, FlatStart, FlatEnd };
   struct Piece { PathPoint Start; PathPoint End; PieceType Type; };
   using Path = std::vector<Piece>;

   const IGirderLayout& m_Layout;
   const CSplicedGirderData& m_Girder;
   const WBFL::GenericBridge::SuperstructureMember& m_Member;
   StressingIntervals m_Intervals;
   ReportProblem m_Report;

   Path CreateLinearPath(DuctIndexType ductIdx, const CLinearDuctGeometry& geometry) const;
   Path CreateParabolicPath(DuctIndexType ductIdx, const CParabolicDuctGeometry& geometry) const;
   bool AddPiece(Path& path, const PathPoint& start, const PathPoint& end, PieceType type, DuctIndexType ductIdx, SpanIndexType spanIdx, LPCTSTR name) const;
   void AddTendons(std::vector<TendonPtr>& tendons, const Path& path, const WBFL::GenericBridge::GirderSection& section, const std::function<WBFL::GenericBridge::Tendon(WebIndexType)>& create) const;

   PathPoint GetPoint(Float64 Xg, Float64 offset, CDuctGeometry::OffsetType offsetType) const;
   Float64 GetStartOfPath(PierIndexType startPierIdx) const;
   Float64 GetEndOfPath(PierIndexType endPierIdx) const;
};

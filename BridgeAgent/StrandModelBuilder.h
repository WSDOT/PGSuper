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

#include "SegmentStrandModel.h"
#include <PGSuperTypes.h>

class CPrecastSegmentData;
class CStrandRow;
class GirderLibraryEntry;

/// @brief Creates the strands of a girder segment from the bridge description and the girder library
class CStrandModelBuilder
{
public:
   using Range = WBFL::GenericBridge::HarpedStrandMover::Range;

   /// @param segment the input
   /// @param girderEntry the girder of the segment in the library
   /// @param model the segment in the bridge model
   /// All of them must exist as long as this object.
   CStrandModelBuilder(const CPrecastSegmentData& segment, const GirderLibraryEntry& girderEntry, const WBFL::GenericBridge::GirderSegment& model);

   /// @brief Creates the strand grids. There are no strands in them.
   /// @param harpingPoints where the harping points are if they are input, from the start of the segment
   /// @param startEndDistance from the start of the segment to the bearing
   /// @param endEndDistance from the bearing to the end of the segment
   std::unique_ptr<CSegmentStrandModel> CreateModel(const std::array<Float64, 4>& harpingPoints, Float64 startEndDistance, Float64 endEndDistance) const;

   /// @brief Creates the strands that are input, in the grids
   CSegmentStrandModel::Arrangement CreateArrangement(const CSegmentStrandModel& model) const;

   /// @brief Creates the strands that are input one by one, not in a grid
   WBFL::GenericBridge::GirderStrands CreateStrands(const std::array<Float64, 4>& harpingPoints) const;

   /// @brief Creates the objects that move the harped strands, for the height of the segment at each harping point
   CSegmentStrandModel::HarpingPointArray<CSegmentStrandModel::MoverPtr> CreateMovers(const CSegmentStrandModel& model) const;

   /// @brief Lowest and highest elevation of the adjustable strands, in girder coordinates
   /// @param girderEntry the girder in the library
   /// @param type how the adjustable strands are used
   /// @param isEnd true for the ends of the girder, false for the harping points
   /// @param Hg height of the girder there
   static Range GetAdjustmentLimits(const GirderLibraryEntry& girderEntry, pgsTypes::AdjustableStrandType type, bool isEnd, Float64 Hg);

   /// @brief Creates the grid for straight or temporary strands of a girder in the library
   /// @param end the end of the girder
   /// @param Hg height of the girder there
   static WBFL::GenericBridge::StrandGrid CreateGrid(const GirderLibraryEntry& girderEntry, pgsTypes::StrandType type, pgsTypes::MemberEndType end, Float64 Hg);

   /// @brief Creates the grid for harped strands of a girder in the library
   /// @param isEnd true for the ends of the girder, false for the harping points
   /// @param end the end of the girder, or the closest one to the harping point
   /// @param Hg height of the girder there
   static WBFL::GenericBridge::StrandGrid CreateHarpedGrid(const GirderLibraryEntry& girderEntry, bool isEnd, pgsTypes::MemberEndType end, Float64 Hg);

private:
   const CPrecastSegmentData& m_Segment;
   const GirderLibraryEntry& m_GirderEntry;
   const WBFL::GenericBridge::GirderSegment& m_Model;

   Float64 GetHeight(Float64 Xs) const;
   std::array<Float64, 4> GetElevations(const CStrandRow& strandRow, const std::array<Float64, 4>& harpingPoints) const;
   CSegmentStrandModel::HarpingPointArray<Float64> GetLibraryHarpingPoints(Float64 startEndDistance, Float64 endEndDistance) const;
   CSegmentStrandModel::HarpingPointArray<Float64> GetHarpedOffsets(const CSegmentStrandModel& model, const WBFL::GenericBridge::StrandFill& fill) const;
   CSegmentStrandModel::Grids CreateGridsFromRows(const std::array<Float64, 4>& harpingPoints) const;
   CSegmentStrandModel::Grids CreateGridsFromLibrary(Float64 startEndDistance, Float64 endEndDistance) const;
};

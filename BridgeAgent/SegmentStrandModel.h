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

#include <GenericBridgeModel/GirderStrands.h>
#include <GenericBridgeModel/HarpedStrandMover.h>

/// @brief The strands of a girder segment that are placed in strand grids
///
/// It answers questions about the strands of the segment, and creates other arrangements of strands in the same grids for design.
class CSegmentStrandModel
{
public:
   using StrandType = WBFL::GenericBridge::StrandType;
   using GirderEnd = WBFL::GenericBridge::GirderEnd;
   using StrandGrid = WBFL::GenericBridge::StrandGrid;
   using StrandFill = WBFL::GenericBridge::StrandFill;
   using MoverPtr = std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover>;

   /// @brief The sections where the harped strands are given, in the order along the segment
   enum HarpingPoint { Start, Left, Right, End, HarpingPointCount };
   template <typename T> using HarpingPointArray = std::array<T, HarpingPointCount>;

   /// @brief The places where strands can be
   struct Grids
   {
      std::array<StrandGrid, 2> Straight; ///< at the start and at the end of the segment
      std::array<StrandGrid, 2> Temporary; ///< at the start and at the end of the segment
      HarpingPointArray<StrandGrid> Harped;
      HarpingPointArray<Float64> HarpingPoints{}; ///< from the start of the segment
      bool HasSameHarpedGrid{ true }; ///< true if the harped strands have the same grid at the ends and at the harping points
      bool CanHaveOddHarpedStrands = false; // an odd strand is at another grid point at the harping points than at the ends
      bool AreTemporaryStrandsStraight{ true }; ///< true if the temporary strands are pretensioned
   };

   /// @brief The strands in the grids
   struct Arrangement
   {
      std::array<StrandFill, 3> Fill; ///< for each type of strand
      HarpingPointArray<Float64> HarpedOffset{}; ///< how far the harped strands are moved up
      HarpingPointArray<MoverPtr> Mover; ///< how the harped strands are moved. Without a mover they go straight up.
      WBFL::GenericBridge::StrandDebonding Debonding; ///< of the straight strands
   };

   /// @param segment the segment. It must exist as long as this object.
   CSegmentStrandModel(const WBFL::GenericBridge::GirderSegment& segment, Grids grids);

   const Grids& GetGrids() const;

   void SetArrangement(Arrangement arrangement);
   const Arrangement& GetArrangement() const;

   /// @brief The strands of the segment
   const WBFL::GenericBridge::GirderStrands& GetStrands() const;

   /// @brief Creates other strands for the segment, without changing its strands
   WBFL::GenericBridge::GirderStrands CreateStrands(const Arrangement& arrangement) const;

   /// @brief The straight or temporary strands at an end of the segment
   WBFL::GenericBridge::FilledStrandGrid CreateFilledGrid(StrandType type, GirderEnd end, const StrandFill& fill) const;

   /// @brief The harped strands at one of the sections where they are given
   WBFL::GenericBridge::FilledStrandGrid CreateFilledHarpedGrid(HarpingPoint point, const Arrangement& arrangement) const;

private:
   const WBFL::GenericBridge::GirderSegment* m_Segment;
   Grids m_Grids;
   Arrangement m_Arrangement;
   WBFL::GenericBridge::GirderStrands m_Strands;

   void SetEndToEndStrands(WBFL::GenericBridge::GirderStrands& strands, StrandType type, const Arrangement& arrangement) const;
   void SetHarpedStrands(WBFL::GenericBridge::GirderStrands& strands, const Arrangement& arrangement) const;
};

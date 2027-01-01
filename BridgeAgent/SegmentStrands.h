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

/// @brief The prestressing strands of a girder segment, as they are input or in a trial design
///
/// Strands are placed in strand grids or are input one by one. Locations are measured from the start of the segment and positions are in
/// Girder Section Coordinates. The strands can't be changed: a trial design is another object.
class CSegmentStrands
{
public:
   using GirderStrands = WBFL::GenericBridge::GirderStrands;
   using Point2d = WBFL::Geometry::Point2d;
   using HarpingPoint = CSegmentStrandModel::HarpingPoint;
   template <typename T> using HarpingPointArray = CSegmentStrandModel::HarpingPointArray<T>;

   /// @brief Strands at the same elevation
   struct Row
   {
      Float64 Elevation; ///< for strands in a grid, before the harped strands are adjusted
      std::vector<StrandIndexType> Strands;
   };

   /// @brief A location where debonding ends
   struct DebondSection
   {
      Float64 Length; ///< the debonded length, from the end of the segment
      std::vector<StrandIndexType> Strands;
   };

   /// @brief The strands of a row that are debonded the same
   struct DebondConfiguration
   {
      Float64 Start; ///< debonded length at the start of the segment
      Float64 End; ///< debonded length at the end of the segment
      Point2d CG; ///< at the start of the segment
      std::vector<StrandIndexType> Strands;
   };

   /// @brief The strands in the grids of a segment
   /// @param segment the segment. It must exist as long as this object.
   /// @param model the grids and their strands
   CSegmentStrands(const WBFL::GenericBridge::GirderSegment& segment, std::shared_ptr<const CSegmentStrandModel> model);

   /// @brief Strands that are input one by one
   /// @param segment the segment. It must exist as long as this object.
   CSegmentStrands(const WBFL::GenericBridge::GirderSegment& segment, GirderStrands strands, const HarpingPointArray<Float64>& harpingPoints);

   const GirderStrands& GetStrands() const;

   /// @brief Returns true if the strands are in strand grids
   bool HasGrids() const;

   /// @brief The strand grids. Only for strands in grids.
   const CSegmentStrandModel::Grids& GetGrids() const;

   /// @brief The strands in the grids. Only for strands in grids.
   const CSegmentStrandModel::Arrangement& GetArrangement() const;

   /// @brief Where the harped strands change direction, from the start of the segment
   const HarpingPointArray<Float64>& GetHarpingPoints() const;

   /// @brief The strands of a trial design in the same grids. Only for strands in grids.
   CSegmentStrands CreateTrial(const PRESTRESSCONFIG& config) const;

   /// @brief The strands with other strands of one type. Only for strands in grids.
   CSegmentStrands CreateTrial(pgsTypes::StrandType type, const WBFL::GenericBridge::StrandFill& fill) const;

   /// @param type a type of strand, or Permanent
   StrandIndexType GetStrandCount(pgsTypes::StrandType type) const;

   /// @brief The strands in the cross section, bonded or not. Before the start and after the end of the segment they are the same as there.
   std::vector<Point2d> GetPositions(pgsTypes::StrandType type, Float64 Xs) const;

   /// @brief The rows of strands, from bottom to top
   ///
   /// The harped strands of a grid have the rows of the grid at the closest end where they go down, and those of the grid at the left harping
   /// point between the harping points.
   std::vector<Row> GetRows(pgsTypes::StrandType type, Float64 Xs) const;

   /// @brief The number of strands that are debonded at an end of the segment
   StrandIndexType GetDebondedStrandCount(pgsTypes::StrandType type, pgsTypes::MemberEndType end) const;

   /// @brief The number of strands of a row that are debonded. For strands in a grid, at the end of the segment where there are more.
   StrandIndexType GetDebondedStrandCount(pgsTypes::StrandType type, const Row& row) const;

   /// @brief Returns true if the leftmost or the rightmost strand of a row is debonded
   bool IsExteriorStrandDebonded(pgsTypes::StrandType type, const Row& row) const;

   /// @brief The locations where debonding ends, in the order along the segment
   std::vector<DebondSection> GetDebondSections(pgsTypes::StrandType type, pgsTypes::MemberEndType end) const;

   /// @brief The debonded strands of a row, grouped by their debonded lengths
   std::vector<DebondConfiguration> GetDebondConfigurations(pgsTypes::StrandType type, const Row& row) const;

   /// @brief The slope of the steepest harped strand, as run/rise, also if the bottom of the girder isn't level. Float64_Max if they are level.
   Float64 GetMaxHarpedStrandSlope(Float64 Xs) const;

   /// @brief The slope of the center of gravity of the harped strands, as run/rise, also if the bottom of the girder isn't level. Float64_Max if it is level.
   Float64 GetAverageHarpedStrandSlope(Float64 Xs) const;

   /// @brief True if the harped strands get farther from the bottom of the girder toward the harping points. This is likely an input error.
   /// Strands along the bottom of a haunched segment go up too, but aren't upside down.
   bool IsHarpedStrandDrapeUpsideDown() const;

   /// @brief The elevation of the highest harped strand at two sections. 0 if there are no harped strands.
   Float64 GetHighestHarpedStrand(HarpingPoint point1, HarpingPoint point2) const;

private:
   const WBFL::GenericBridge::GirderSegment* m_Segment;
   std::shared_ptr<const CSegmentStrandModel> m_Model; // nullptr if the strands are input one by one
   CSegmentStrandModel::Arrangement m_Arrangement; // of the strands in grids
   HarpingPointArray<Float64> m_HarpingPoints;
   GirderStrands m_Strands;

   CSegmentStrands(const CSegmentStrands& other, CSegmentStrandModel::Arrangement arrangement);

   bool IsDebonded(pgsTypes::StrandType type, StrandIndexType strandIdx, pgsTypes::MemberEndType end) const;
   std::vector<Float64> GetHarpedStrandRises(Float64 Xs, Float64* pRun) const;
   std::vector<Float64> GetHarpedStrandRises(HarpingPoint point1, HarpingPoint point2) const;
};

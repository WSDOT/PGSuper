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

#include <IFace\AnalysisResults.h>
#include <vector>

namespace PGS
{
   namespace Analysis
   {
      /// @brief An abrupt change of the section of a segment, for example where an end block ends
      ///
      /// Centroids, and the strand positions below, are measured from the center of the top of the girder, X to the right and Y up
      struct SectionTransition
      {
         Float64 Location; ///< from the start of the segment
         WBFL::Geometry::Point2d LeftCentroid;
         WBFL::Geometry::Point2d RightCentroid;
      };

      /// @brief Eccentricity of strands, positive if they are to the right of the centroid (X) and below it (Y)
      WBFL::Geometry::Point2d GetEccentricity(const WBFL::Geometry::Point2d& centroid, const WBFL::Geometry::Point2d& strands);

      /// @brief Position of strands with this eccentricity. The opposite of GetEccentricity.
      WBFL::Geometry::Point2d GetStrandPosition(const WBFL::Geometry::Point2d& centroid, const WBFL::Geometry::Point2d& eccentricity);

      /// @brief Returns the transition at a location, or nullptr
      const SectionTransition* FindTransition(const std::vector<SectionTransition>& transitions, Float64 location);

      /// @brief How much the vertical eccentricity of straight strands changes at the transitions between two locations, without those at the locations
      Float64 GetEccentricityChange(const std::vector<SectionTransition>& transitions, Float64 start, Float64 end);

      /// @brief Adds the moments of a strand force at a transition. There are two, in opposite directions, each with the eccentricity
      /// on its side of the transition. The axial forces cancel.
      /// @param loads the loads get two more, the one of the left side first
      /// @param transition the transition. The strands are bonded on both sides of it.
      /// @param P force in the strands
      /// @param strands position of the strands at the transition
      /// @param precamber precamber of the segment
      /// @param segmentLength length of the segment
      void AddTransitionMoments(std::vector<EquivPretensionLoad>& loads, const SectionTransition& transition, Float64 P, const WBFL::Geometry::Point2d& strands, Float64 precamber, Float64 segmentLength);
   }
}

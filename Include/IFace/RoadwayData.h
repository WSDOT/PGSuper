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

/// \file RoadwayData.h
/// The profile and the cross sections of the roadway, as the user enters them (IRoadwayData in IFace/Project.h).
/// Only data. It doesn't need MFC or the other data of the project, so conversions to and from other formats can be unit tested.

#include <WBFLTypes.h>
#include <vector>

struct VertCurveData
{
   Float64 PVIStation{ 0.0 };
   Float64 ExitGrade{ 0.0 };
   Float64 L1{ 0.0 };
   Float64 L2{ 0.0 };

   bool operator==(const VertCurveData& other) const
   {
      return (PVIStation == other.PVIStation) && 
             (ExitGrade == other.ExitGrade) && 
             (L1 == other.L1) && 
             (L2 == other.L2);
   }
};

struct ProfileData2
{
   Float64 Station{ 0.0 };
   Float64 Elevation{ 0.0 };
   Float64 Grade{ 0.0 };
   std::vector<VertCurveData> VertCurves;

   bool operator==(const ProfileData2& other) const
   {
      if ( Station != other.Station)
      {
         return false;
      }

      if ( Elevation != other.Elevation)
      {
         return false;
      }

      if ( Grade != other.Grade)
      {
         return false;
      }

      if ( VertCurves != other.VertCurves )
      {
         return false;
      }

      return true;
   }

   bool operator!=(const ProfileData2& other) const
   {
      return !operator==(other);
   }
};

struct RoadwaySegmentData
{
   Float64 Length{ 0.0 };
   Float64 Slope{ 0.0 };

   bool operator==(const RoadwaySegmentData& other) const
   {
      if (Length != other.Length)
      {
         return false;
      }

      if (Slope != other.Slope)
      {
         return false;
      }

      return true;
   }
};

struct RoadwaySectionTemplate
{
   Float64 Station{ 0.0 };
   Float64 LeftSlope{ 0.0 };
   Float64 RightSlope{ 0.0 };
   std::vector<RoadwaySegmentData> SegmentDataVec; // only used if number of slope segments > 2

   bool operator==(const RoadwaySectionTemplate& other) const
   {
      return (Station == other.Station) &&
             (LeftSlope == other.LeftSlope) &&
             (RightSlope == other.RightSlope) &&
             (SegmentDataVec == other.SegmentDataVec);
   }
};

struct RoadwaySectionData
{
   enum SlopeMeasure {RelativeToAlignmentPoint,FromLeftEdge};
   SlopeMeasure slopeMeasure{ RelativeToAlignmentPoint };
   IndexType NumberOfSegmentsPerSection{ 2 }; // Always have at least 2 outer infinite segments. Inner segments add to this
   IndexType AlignmentPointIdx{ 0 };   // Not zero based. No ridge points at ends of outer segments. For 2 segment case, this value is 1.
   IndexType ProfileGradePointIdx{ 0 }; // Not zero based. No ridge points at ends of outer segments. For 2 segment case, this value is 1. If PGL and Alignment are the same, this is equal to AlignmentRidgePointIdx

   std::vector<RoadwaySectionTemplate> RoadwaySectionTemplates;

   bool operator==(const RoadwaySectionData& other) const
   {
      if (slopeMeasure != other.slopeMeasure)
         return false;

      if (NumberOfSegmentsPerSection != other.NumberOfSegmentsPerSection)
         return false;

      if (AlignmentPointIdx != other.AlignmentPointIdx)
         return false;

      if (ProfileGradePointIdx != other.ProfileGradePointIdx)
         return false;

      return RoadwaySectionTemplates == other.RoadwaySectionTemplates;
   }

   bool operator!=(const RoadwaySectionData& other) const
   {
      return !operator==(other);
   }
};

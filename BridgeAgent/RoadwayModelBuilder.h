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

#include <CoordGeom/CoordGeom.h>
#include <PgsExt/InputStatus.h>
#include <functional>
#include <map>
#include <memory>

struct AlignmentData2;
struct ProfileData2;
struct RoadwaySectionData;
class CBridgeDescription2;

namespace PGS::Roadway
{
   /// @brief Creates the coordinate geometry model of the roadway (alignment, profile and surface) from the input
   ///
   /// The model is in the coordinate system of the input. The bridge agent moves a copy of the alignment to its local coordinate system.
   class RoadwayModelBuilder
   {
   public:
      // IDs of the alignment, the profile and the surface in the model
      static constexpr IDType AlignmentID = 999;
      static constexpr IDType ProfileID = 999;
      static constexpr IDType SurfaceID = 999;

      /// @brief Tells the user about a problem with the input
      /// The parameters are the severity, the rule, the message, and the page of the alignment dialog with the input
      using ReportProblem = std::function<void(PGS::Severity severity, LPCTSTR rule, const std::_tstring& message, LPCTSTR page)>;

      /// @brief The curves of the model
      /// The key is the position of the curve in the model. The value is the position of the curve in the input and the ID of the curve in the model.
      /// The positions can be different, because an input curve with a zero radius is a point, and not a curve, in the model.
      using CurveKeys = std::map<IndexType, std::pair<IndexType, IDType>>;

      RoadwayModelBuilder(const AlignmentData2& alignment, const ProfileData2& profile, const RoadwaySectionData& sections, ReportProblem reportProblem);

      /// @param bridge the roadway surface is made wider and longer than this bridge
      std::shared_ptr<WBFL::COGO::Model> CreateModel(const CBridgeDescription2& bridge);

      const CurveKeys& GetHorizontalCurveKeys() const { return m_HorizontalCurveKeys; }
      const CurveKeys& GetVerticalCurveKeys() const { return m_VerticalCurveKeys; }

   private:
      void AddAlignment();
      void AddHorizontalCurves();
      void AddAlignmentPoint(const WBFL::Geometry::Point2d& point);
      void AddProfile();
      void AddVerticalCurves();
      void AddSurface(const CBridgeDescription2& bridge);
      void AddLevelSurface(Float64 width, Float64 startStation, Float64 endStation);
      void AddSurfaceFromTemplates(Float64 width, Float64 startStation, Float64 endStation);

      /// @brief Range of stations of the surface. It covers the bridge, the alignment, the profile, and the reference point.
      std::pair<Float64, Float64> GetSurfaceStationRange(const CBridgeDescription2& bridge) const;

      const AlignmentData2& m_AlignmentData;
      const ProfileData2& m_ProfileData;
      const RoadwaySectionData& m_SectionData;
      ReportProblem m_ReportProblem;

      std::shared_ptr<WBFL::COGO::Model> m_Model;
      IDType m_NextPointID = 0; // of the points of the alignment
      CurveKeys m_HorizontalCurveKeys;
      CurveKeys m_VerticalCurveKeys;
   };
}

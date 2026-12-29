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

#include "stdafx.h"
#include "PierBuilder.h"
#include <PsgLib/PierData2.h>

namespace Native = WBFL::GenericBridge;

namespace
{
   Native::PierType GetType(pgsTypes::PierType type)
   {
      switch (type)
      {
      case pgsTypes::pctContinuous: return Native::PierType::Continuous;
      case pgsTypes::pctIntegral: return Native::PierType::Integral;
      default: return Native::PierType::Expansion;
      }
   }

   Native::PointDefinedCrossBeam::Line GetLine(const CPierPointData& point)
   {
      using LineType = Native::PointDefinedCrossBeam::LineType;
      switch (point.GetTransitionType())
      {
      case CPierPointData::ttArcUpward: return { LineType::ArcUpward, point.GetRadius() };
      case CPierPointData::ttArcDownward: return { LineType::ArcDownward, point.GetRadius() };
      default: return {};
      }
   }
}

CPierBuilder::CPierBuilder(const CPierData2& pier, const Superstructure& superstructure) : m_Pier(pier), m_Superstructure(superstructure)
{
}

std::shared_ptr<const Native::Pier> CPierBuilder::CreatePier() const
{
   auto pier = std::make_shared<Native::Pier>();
   pier->SetType(GetType(m_Superstructure.Connection));
   pier->SetSkewAngle(m_Superstructure.SkewAngle);
   pier->SetCurbLineOffset(m_Superstructure.CurbLineOffset);
   pier->SetDeck(m_Superstructure.DeckProfile, m_Superstructure.DeckThickness);
   pier->SetColumnLayout(CreateColumnLayout());
   pier->SetCrossBeam(CreateCrossBeam());
   return pier;
}

Native::LeftRight CPierBuilder::GetOverhang() const
{
   Float64 left, right;
   m_Pier.GetXBeamOverhangs(&left, &right);
   return { left, right };
}

std::shared_ptr<const Native::CrossBeam> CPierBuilder::CreateCrossBeam() const
{
   Native::LeftRight H1, H2, X1, X2;
   m_Pier.GetXBeamDimensions(pgsTypes::stLeft, &H1.Left, &H2.Left, &X2.Left, &X1.Left);
   m_Pier.GetXBeamDimensions(pgsTypes::stRight, &H1.Right, &H2.Right, &X2.Right, &X1.Right);
   const Native::CrossBeam::Dimensions dimensions{ m_Superstructure.UpperCrossBeamHeight, m_Superstructure.UpperCrossBeamWidth, m_Pier.GetXBeamWidth(), H1, X1 };

   if (m_Pier.GetPierLayoutType() == pgsTypes::pltScalloped)
   {
      const ColumnIndexType nColumns = m_Pier.GetColumnCount();
      std::vector<Float64> depths, radii{ m_Pier.GetXBeamOverhangRadius(pgsTypes::stLeft) };
      for (ColumnIndexType colIdx = 0; colIdx < nColumns; colIdx++)
      {
         depths.push_back(m_Pier.GetColumnScallopDepth(colIdx));
         if (colIdx + 1 < nColumns) radii.push_back(m_Pier.GetColumnScallopRadius(colIdx));
      }
      radii.push_back(m_Pier.GetXBeamOverhangRadius(pgsTypes::stRight));
      return std::make_shared<Native::ScallopedCrossBeam>(dimensions, depths, radii);
   }

   if (m_Pier.GetPierLayoutType() == pgsTypes::pltUserDefined)
   {
      const auto overhang = GetOverhang();
      auto input = m_Pier.GetPierPointData();
      CPierPointData::UpdateEndPoint(input, overhang.Left + m_Pier.GetColumnSpacingWidth() + overhang.Right - X1.Left - X1.Right, H1.Right);

      // The last point is the bottom right corner. The cross beam makes the corners itself.
      std::vector<Native::PointDefinedCrossBeam::BottomPoint> points;
      std::vector<Native::PointDefinedCrossBeam::Line> lines;
      for (const auto& point : input)
      {
         lines.push_back(GetLine(point));
         if (!point.IsEndPoint()) points.push_back({ point.Get_X(), point.Get_Y() });
      }
      return std::make_shared<Native::PointDefinedCrossBeam>(dimensions, points, lines);
   }

   return std::make_shared<Native::BasicCrossBeam>(dimensions, H2, X2);
}

Native::ColumnLayout CPierBuilder::CreateColumnLayout() const
{
   std::vector<Native::Column> columns;
   std::vector<Float64> spacing;
   const ColumnIndexType nColumns = m_Pier.GetColumnCount();
   for (ColumnIndexType colIdx = 0; colIdx < nColumns; colIdx++)
   {
      const auto& column = m_Pier.GetColumnData(colIdx);
      const Float64 value = column.GetColumnHeight(); // or the elevation of its base
      columns.push_back(column.GetColumnHeightMeasurementType() == CColumnData::chtHeight ? Native::Column::FromHeight(value) : Native::Column::FromBaseElevation(value));
      if (colIdx + 1 < nColumns) spacing.push_back(m_Pier.GetColumnSpacing(colIdx));
   }

   ColumnIndexType refIdx;
   Float64 refOffset;
   pgsTypes::OffsetMeasurementType measure;
   m_Pier.GetTransverseOffset(&refIdx, &refOffset, &measure);
   if (measure == pgsTypes::omtBridge) refOffset += m_Superstructure.AlignmentOffset; // the model measures from the alignment
   return Native::ColumnLayout(std::move(columns), Native::TransverseLayout(std::move(spacing), refIdx, refOffset), GetOverhang());
}

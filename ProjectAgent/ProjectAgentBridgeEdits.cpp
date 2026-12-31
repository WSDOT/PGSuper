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

// The small edits of the bridge: each function changes only the data it is given. See IBridgeDescription and IProjectEdit.

#include "stdafx.h"
#include <IFace/Project.h> // before the agent, whose header needs the event sinks
#include "ProjectAgentImp.h"
#include "EditableProject.h"
#include "ProjectEditCheck.h"
#include <IFace/BeamFactory.h>
#include <PsgLib/PGSExceptions.h>
#include <CoordGeom/Angle.h>
#include <CoordGeom/Direction.h>
#include <CoordGeom/XCoordGeom.h>
#include <algorithm>
#include <cwctype>

namespace
{
   // Checks a value that comes from a list of choices
   template <class E>
   void RequireChoice(E value, std::initializer_list<E> choices, LPCTSTR what)
   {
      if (std::find(choices.begin(), choices.end(), value) == choices.end())
      {
         PGS_THROW_INPUT(InvalidValue, std::_tstring(_T("The ")) + what + _T(" isn't one of the choices."), { {what, (Int64)value} });
      }
   }

   // Checks the orientation of a pier or a temporary support in the way the bridge model reads it (CBridgeAgentImp::GetSkewAngle).
   // The skew of a bearing depends on the alignment, so the Bridge agent checks it (CBridgeAgentImp::CheckSkewAngles).
   void RequireOrientation(const std::_tstring& orientation)
   {
      auto text = orientation;
      std::transform(text.begin(), text.end(), text.begin(), [](auto c) { return (TCHAR)std::towupper(c); });
      if (text == _T("N") || text == _T("NORMAL")) return;

      try
      {
         if (!text.empty() && (text.front() == _T('N') || text.front() == _T('S')))
         {
            WBFL::COGO::Direction direction;
            direction.FromString(orientation);
            return;
         }

         WBFL::COGO::Angle angle;
         angle.FromString(orientation);
         if (::IsLE(fabs(angle.GetValue()), MAX_SKEW_ANGLE)) return;
      }
      catch (const WBFL::COGO::XCoordGeom&)
      {
         // the message below says what is wrong
      }
      PGS_THROW_INPUT(InvalidValue, _T("The orientation \"") + orientation + _T("\" isn't \"Normal\", a skew angle of 88 degrees or less, or a bearing."), { {_T("orientation"), orientation} });
   }

   const PGS::Beams::BeamFactory& GetFactory(const GirderLibraryEntry* pEntry, std::shared_ptr<PGS::Beams::BeamFactory>& factory)
   {
      PRECONDITION_NOT_NULL(pEntry);
      factory = pEntry->GetBeamFactory();
      PRECONDITION_NOT_NULL(factory);
      return *factory;
   }
}

/// Makes a change of the bridge in an edit, if the new value is different
template <class F>
void CProjectAgentImp::EditBridge(LPCTSTR name, bool bIsDifferent, F change)
{
   WBFL::EAF::EditScope edit(m_Edits, name);
   if (bIsDifferent)
   {
      change();
      Fire_BridgeChanged();
   }
   edit.Commit();
}

WBFL::EAF::EditScope CProjectAgentImp::Edit(std::_tstring name)
{
   return WBFL::EAF::EditScope(m_Edits, std::move(name));
}

void CProjectAgentImp::UpdateAgents()
{
   m_Edits.UpdateAgents();
}

void CProjectAgentImp::TryOut(const std::function<void()>& change, const std::function<void()>& calculate)
{
   m_Edits.TryOut(change, calculate);
}

bool CProjectAgentImp::DiscardResults()
{
   if (0 < m_EventHoldCount) return false; // an edit is open

   // The document's proxy agent gets this event too and would update the windows. They may be in the middle of an update.
   struct HoldUIEvents
   {
      explicit HoldUIEvents(std::shared_ptr<IUIEvents> pEvents) : m_pEvents(std::move(pEvents)) { if (m_pEvents) m_pEvents->HoldEvents(); }
      ~HoldUIEvents() { if (m_pEvents) m_pEvents->CancelPendingEvents(); }
      std::shared_ptr<IUIEvents> m_pEvents; // none without windows
   } hold(GetUIEvents());

   // Every agent discards everything after this event. Fire_BridgeChanged isn't used because it also updates the input.
   // An agent that fails here can't discard its results, so the exception ends the program (EventSinkManager::Fire).
   CProxyIBridgeDescriptionEventSink<CProjectAgentImp>::Fire(_T("OnBridgeChanged"), &IBridgeDescriptionEventSink::OnBridgeChanged, nullptr);
   return true;
}

//////////////////////////////////////////////////////////////////////
// The whole bridge

void CProjectAgentImp::SetAlignmentOffset(Float64 offset)
{
   m_Check.Number(offset, _T("alignment offset"));
   EditBridge(_T("Set alignment offset"), offset != m_BridgeDescription.GetAlignmentOffset(), [&] { m_BridgeDescription.SetAlignmentOffset(offset); });
}

void CProjectAgentImp::SetPierDisplaySettings(pgsTypes::DisplayEndSupportType startSupport, pgsTypes::DisplayEndSupportType endSupport, PierIndexType startPierNumber)
{
   RequireChoice(startSupport, { pgsTypes::desAbutment, pgsTypes::desPier }, _T("type of the first support"));
   RequireChoice(endSupport, { pgsTypes::desAbutment, pgsTypes::desPier }, _T("type of the last support"));

   const bool bIsDifferent = startSupport != m_BridgeDescription.GetDisplayStartSupportType() || endSupport != m_BridgeDescription.GetDisplayEndSupportType()
      || startPierNumber != m_BridgeDescription.GetDisplayStartingPierNumber();
   EditBridge(_T("Set pier labels"), bIsDifferent, [&] { m_BridgeDescription.SetPierDisplaySettings(startSupport, endSupport, startPierNumber); });
}

void CProjectAgentImp::SetGirderFamily(LPCTSTR strGirderName)
{
   PRECONDITION_NOT_NULL(strGirderName);
   m_Check.GirderEntry(strGirderName);

   const GirderLibraryEntry* pEntry = GetGirderEntry(strGirderName);
   std::shared_ptr<PGS::Beams::BeamFactory> pFactory;
   const auto& factory = GetFactory(pEntry, pFactory);

   // Find the new spacing before anything is changed
   auto spacingType = m_BridgeDescription.GetGirderSpacingType();
   Float64 spacing = m_BridgeDescription.GetGirderSpacing();
   Float64 topWidth = -1;
   if (!factory.IsSupportedBeamSpacing(spacingType))
   {
      const auto oldType = spacingType;
      const auto oldSpacing = spacing;
      const auto converted = factory.ConvertBeamSpacing(pEntry->GetDimensions(), oldType, oldSpacing);
      if (!converted)
      {
         PGS_THROW_INPUT(InvalidValue, _T("The girder spacing can't be changed to one that this type of girder can have."), { {_T("name"), std::_tstring(strGirderName)} });
      }
      spacingType = converted->Type;
      spacing = converted->Spacing;
      topWidth = converted->TopWidth;
   }

   const auto deckType = m_BridgeDescription.GetDeckDescription()->GetDeckType();
   if (!factory.IsSupportedDeckType(deckType, spacingType))
   {
      PGS_THROW_INPUT(InvalidValue, _T("The bridge has a type of deck that this type of girder can't have. Change the deck first, in the same edit."), { {_T("name"), std::_tstring(strGirderName)} });
   }

   WBFL::EAF::EditScope edit(m_Edits, _T("Set girder family"));

   m_BridgeDescription.SetGirderFamilyName(factory.GetGirderFamilyName().c_str());
   UseSameGirderForEntireBridge(true); // the groups can't have girders of the old family
   SetGirderName(strGirderName);

   if (topWidth >= 0)
   {
      SetGirderSpacingType(spacingType);
      m_BridgeDescription.SetGirderSpacing(spacing);
      m_BridgeDescription.SetGirderTopWidth(pgsTypes::twtSymmetric, topWidth, 0.0);
   }

   if (!factory.IsSupportedGirderOrientation(m_BridgeDescription.GetGirderOrientation()))
   {
      m_BridgeDescription.SetGirderOrientation(factory.GetSupportedGirderOrientation().front());
   }

   if (!factory.IsSupportedWorkPointLocation(spacingType, m_BridgeDescription.GetWorkPointLocation()))
   {
      m_BridgeDescription.SetWorkPointLocation(factory.GetSupportedWorkPointLocations(spacingType).front());
   }

   Fire_BridgeChanged();
   edit.Commit();
}

void CProjectAgentImp::SetGirderOrientation(pgsTypes::GirderOrientationType orientation)
{
   // A type of girder that can't have it is found when the edit is committed (CBridgeDescription2::Validate)
   EditBridge(_T("Set girder orientation"), orientation != m_BridgeDescription.GetGirderOrientation(), [&] { m_BridgeDescription.SetGirderOrientation(orientation); });
}

void CProjectAgentImp::SetWorkPointLocation(pgsTypes::WorkPointLocation location)
{
   RequireChoice(location, { pgsTypes::wplTopGirder, pgsTypes::wplBottomGirder }, _T("work point location"));
   EditBridge(_T("Set work point location"), location != m_BridgeDescription.GetWorkPointLocation(), [&] { m_BridgeDescription.SetWorkPointLocation(location); });
}

void CProjectAgentImp::SetGirderTopWidth(pgsTypes::TopWidthType type, Float64 left, Float64 right)
{
   RequireChoice(type, { pgsTypes::twtSymmetric, pgsTypes::twtCenteredCG, pgsTypes::twtAsymmetric }, _T("top width type"));
   m_Check.NotNegative(left, _T("top width"));
   m_Check.NotNegative(right, _T("right top width"));

   pgsTypes::TopWidthType oldType;
   Float64 oldLeft, oldRight;
   m_BridgeDescription.GetGirderTopWidth(&oldType, &oldLeft, &oldRight);
   EditBridge(_T("Set girder top width"), type != oldType || left != oldLeft || right != oldRight, [&] { m_BridgeDescription.SetGirderTopWidth(type, left, right); });
}

void CProjectAgentImp::SetReferenceGirder(GirderIndexType gdrIdx, Float64 offset, pgsTypes::OffsetMeasurementType offsetType)
{
   if (gdrIdx != INVALID_INDEX && m_BridgeDescription.GetMaxGirderCount() <= gdrIdx)
   {
      PGS_THROW_INPUT(InvalidValue, _T("The bridge doesn't have the reference girder."), { {_T("girder"), gdrIdx} });
   }
   m_Check.Number(offset, _T("offset of the reference girder"));
   RequireChoice(offsetType, { pgsTypes::omtAlignment, pgsTypes::omtBridge }, _T("offset measurement type"));

   const bool bIsDifferent = gdrIdx != m_BridgeDescription.GetRefGirder() || offset != m_BridgeDescription.GetRefGirderOffset() || offsetType != m_BridgeDescription.GetRefGirderOffsetType();
   EditBridge(_T("Set reference girder"), bIsDifferent, [&]
   {
      m_BridgeDescription.SetRefGirder(gdrIdx);
      m_BridgeDescription.SetRefGirderOffset(offset);
      m_BridgeDescription.SetRefGirderOffsetType(offsetType);
   });
}

void CProjectAgentImp::SetRailingSystem(pgsTypes::TrafficBarrierOrientation side, const CRailingSystem& railingSystem)
{
   RequireChoice(side, { pgsTypes::tboLeft, pgsTypes::tboRight }, _T("side of the bridge"));
   if (railingSystem.bUseSidewalk)
   {
      m_Check.Positive(railingSystem.Width, _T("sidewalk width"));
      m_Check.NotNegative(railingSystem.LeftDepth, _T("left depth of the sidewalk"));
      m_Check.NotNegative(railingSystem.RightDepth, _T("right depth of the sidewalk"));
   }

   auto* pRailing = side == pgsTypes::tboLeft ? m_BridgeDescription.GetLeftRailingSystem() : m_BridgeDescription.GetRightRailingSystem();
   EditBridge(_T("Set railing system"), railingSystem != *pRailing, [&]
   {
      CBridgeLibraryEntryScope entries(*this);
      *pRailing = railingSystem;
      entries.UseAgain(); // the entries are found by their names
   });
}

void CProjectAgentImp::SetLongitudinalJointMaterial(const CConcreteMaterial& material)
{
   EditBridge(_T("Set longitudinal joint material"), material != m_BridgeDescription.GetLongitudinalJointMaterial(), [&]
   {
      m_BridgeDescription.SetLongitudinalJointMaterial(material);
      m_BridgeDescription.AddMissingCastLongitudinalJointEvent(); // joints of UHPC are structural
   });
}

//////////////////////////////////////////////////////////////////////
// Segments and closure joints

void CProjectAgentImp::SetClosureJointMaterial(const CClosureKey& closureKey, const CConcreteMaterial& material)
{
   m_Check.ClosureJoint(closureKey);
   auto* pClosure = m_BridgeDescription.GetClosureJoint(closureKey);
   EditBridge(_T("Set closure joint material"), material != pClosure->GetConcrete(), [&] { pClosure->SetConcrete(material); });
}

void CProjectAgentImp::SetSegmentVariationType(const CSegmentKey& segmentKey, pgsTypes::SegmentVariationType type)
{
   m_Check.Segment(segmentKey);
   RequireChoice(type, { pgsTypes::svtLinear, pgsTypes::svtParabolic, pgsTypes::svtDoubleLinear, pgsTypes::svtDoubleParabolic, pgsTypes::svtNone }, _T("segment variation"));

   // Without this check, the variation would be put back to one that the girder can have when its library entry is set
   auto* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   const auto* pEntry = pSegment->GetGirder()->GetGirderLibraryEntry();
   std::vector<pgsTypes::SegmentVariationType> supported{ pgsTypes::svtNone };
   if (const auto pFactory = std::dynamic_pointer_cast<PGS::Beams::SplicedBeamFactory>(pEntry->GetBeamFactory()))
   {
      supported = pFactory->GetSupportedSegmentVariations(pEntry->IsVariableDepthSectionEnabled());
   }
   if (std::find(supported.begin(), supported.end(), type) == supported.end())
   {
      PGS_THROW_INPUT(InvalidValue, _T("This type of girder can't have this segment variation."), { {_T("variation"), (Int64)type}, {_T("name"), pEntry->GetName()} });
   }

   EditBridge(_T("Set segment variation"), type != pSegment->GetVariationType(), [&] { pSegment->SetVariationType(type); });
}

void CProjectAgentImp::SetSegmentVariationParameters(const CSegmentKey& segmentKey, pgsTypes::SegmentZoneType zone, Float64 length, Float64 height, Float64 bottomFlangeDepth)
{
   m_Check.Segment(segmentKey);
   RequireChoice(zone, { pgsTypes::sztLeftPrismatic, pgsTypes::sztLeftTapered, pgsTypes::sztRightTapered, pgsTypes::sztRightPrismatic }, _T("segment zone"));
   m_Check.Number(length, _T("length of the zone")); // a negative value is a fraction of the length of the segment
   m_Check.NotNegative(height, _T("height of the segment"));
   m_Check.NotNegative(bottomFlangeDepth, _T("depth of the bottom flange"));

   auto* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   Float64 oldLength, oldHeight, oldDepth;
   pSegment->GetVariationParameters(zone, true, &oldLength, &oldHeight, &oldDepth);
   EditBridge(_T("Set segment variation"), length != oldLength || height != oldHeight || bottomFlangeDepth != oldDepth, [&] { pSegment->SetVariationParameters(zone, length, height, bottomFlangeDepth); });
}

void CProjectAgentImp::SetTopFlangeThickening(const CSegmentKey& segmentKey, pgsTypes::TopFlangeThickeningType type, Float64 thickening)
{
   m_Check.Segment(segmentKey);
   RequireChoice(type, { pgsTypes::tftNone, pgsTypes::tftEnds, pgsTypes::tftMiddle }, _T("top flange thickening"));
   m_Check.NotNegative(thickening, _T("top flange thickening"));

   auto* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   EditBridge(_T("Set top flange thickening"), type != pSegment->TopFlangeThickeningType || thickening != pSegment->TopFlangeThickening, [&]
   {
      pSegment->TopFlangeThickeningType = type;
      pSegment->TopFlangeThickening = thickening;
   });
}

void CProjectAgentImp::SetPrecamber(const CSegmentKey& segmentKey, Float64 precamber)
{
   m_Check.Segment(segmentKey);
   m_Check.Number(precamber, _T("precamber"));

   auto* pSegment = m_BridgeDescription.GetSegment(segmentKey);
   EditBridge(_T("Set precamber"), precamber != pSegment->Precamber, [&] { pSegment->Precamber = precamber; });
}

//////////////////////////////////////////////////////////////////////
// Live load distribution factors

void CProjectAgentImp::SetPositiveMomentLLDF(SpanIndexType spanIdx, GirderIndexType gdrIdx, pgsTypes::LimitState limitState, Float64 g)
{
   m_Check.GirderInSpan(spanIdx, gdrIdx);
   m_Check.NotNegative(g, _T("live load distribution factor"));
   auto* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   EditBridge(_T("Set live load distribution factor"), g != pSpan->GetLLDFPosMoment(gdrIdx, limitState), [&] { pSpan->SetLLDFPosMoment(gdrIdx, limitState, g); });
}

void CProjectAgentImp::SetNegativeMomentLLDF(SpanIndexType spanIdx, GirderIndexType gdrIdx, pgsTypes::LimitState limitState, Float64 g)
{
   m_Check.GirderInSpan(spanIdx, gdrIdx);
   m_Check.NotNegative(g, _T("live load distribution factor"));
   auto* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   EditBridge(_T("Set live load distribution factor"), g != pSpan->GetLLDFNegMoment(gdrIdx, limitState), [&] { pSpan->SetLLDFNegMoment(gdrIdx, limitState, g); });
}

void CProjectAgentImp::SetShearLLDF(SpanIndexType spanIdx, GirderIndexType gdrIdx, pgsTypes::LimitState limitState, Float64 g)
{
   m_Check.GirderInSpan(spanIdx, gdrIdx);
   m_Check.NotNegative(g, _T("live load distribution factor"));
   auto* pSpan = m_BridgeDescription.GetSpan(spanIdx);
   EditBridge(_T("Set live load distribution factor"), g != pSpan->GetLLDFShear(gdrIdx, limitState), [&] { pSpan->SetLLDFShear(gdrIdx, limitState, g); });
}

void CProjectAgentImp::SetPierNegativeMomentLLDF(PierIndexType pierIdx, GirderIndexType gdrIdx, pgsTypes::LimitState limitState, Float64 g)
{
   m_Check.Pier(pierIdx);
   m_Check.GirderAtPier(pierIdx, pierIdx == 0 ? pgsTypes::Ahead : pgsTypes::Back, gdrIdx);
   m_Check.NotNegative(g, _T("live load distribution factor"));
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set live load distribution factor"), g != pPier->GetLLDFNegMoment(gdrIdx, limitState), [&] { pPier->SetLLDFNegMoment(gdrIdx, limitState, g); });
}

//////////////////////////////////////////////////////////////////////
// Piers

void CProjectAgentImp::SetPierOrientation(PierIndexType pierIdx, LPCTSTR strOrientation)
{
   PRECONDITION_NOT_NULL(strOrientation);
   m_Check.Pier(pierIdx);
   RequireOrientation(strOrientation);
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set pier orientation"), std::_tstring(strOrientation) != pPier->GetOrientation(), [&] { pPier->SetOrientation(strOrientation); });
}

void CProjectAgentImp::SetPierModel(PierIndexType pierIdx, pgsTypes::PierModelType modelType, pgsTypes::ColumnLongitudinalBaseFixityType columnFixity, const CConcreteMaterial& concrete)
{
   m_Check.Pier(pierIdx);
   RequireChoice(modelType, { pgsTypes::pmtIdealized, pgsTypes::pmtPhysical }, _T("pier model"));
   RequireChoice(columnFixity, { pgsTypes::cftFixed, pgsTypes::cftPinned }, _T("column fixity"));
   m_Check.Positive(concrete.Fc, _T("concrete strength of the pier"));

   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set pier model"), modelType != pPier->GetPierModelType() || columnFixity != pPier->GetColumnFixity() || concrete != pPier->GetConcrete(), [&]
   {
      pPier->SetPierModelType(modelType);
      pPier->SetColumnFixity(columnFixity);
      pPier->SetConcrete(concrete);
   });
}

void CProjectAgentImp::SetCrossBeamDimensions(PierIndexType pierIdx, pgsTypes::SideType side, Float64 height, Float64 taperHeight, Float64 taperLength, Float64 endSlopeOffset, Float64 overhang)
{
   m_Check.Pier(pierIdx);
   RequireChoice(side, { pgsTypes::stLeft, pgsTypes::stRight }, _T("side of the cross beam"));
   m_Check.Positive(height, _T("height of the cross beam"));
   m_Check.NotNegative(taperHeight, _T("taper height of the cross beam"));
   m_Check.NotNegative(taperLength, _T("taper length of the cross beam"));
   m_Check.NotNegative(endSlopeOffset, _T("end slope of the cross beam"));
   m_Check.NotNegative(overhang, _T("overhang of the cross beam"));

   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   Float64 oldHeight, oldTaperHeight, oldTaperLength, oldEndSlopeOffset;
   pPier->GetXBeamDimensions(side, &oldHeight, &oldTaperHeight, &oldTaperLength, &oldEndSlopeOffset);
   const bool bIsDifferent = height != oldHeight || taperHeight != oldTaperHeight || taperLength != oldTaperLength || endSlopeOffset != oldEndSlopeOffset || overhang != pPier->GetXBeamOverhang(side);
   EditBridge(_T("Set cross beam dimensions"), bIsDifferent, [&]
   {
      pPier->SetXBeamDimensions(side, height, taperHeight, taperLength, endSlopeOffset);
      pPier->SetXBeamOverhang(side, overhang);
   });
}

void CProjectAgentImp::SetCrossBeamWidth(PierIndexType pierIdx, Float64 width)
{
   m_Check.Pier(pierIdx);
   m_Check.Positive(width, _T("width of the cross beam"));
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set cross beam width"), width != pPier->GetXBeamWidth(), [&] { pPier->SetXBeamWidth(width); });
}

void CProjectAgentImp::SetColumnCount(PierIndexType pierIdx, ColumnIndexType nColumns)
{
   m_Check.Pier(pierIdx);
   if (nColumns < 1 || nColumns == INVALID_INDEX) PGS_THROW_INPUT(InvalidValue, _T("A pier must have a column."), { {_T("columns"), nColumns} });
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set number of columns"), nColumns != pPier->GetColumnCount(), [&] { pPier->SetColumnCount(nColumns); });
}

void CProjectAgentImp::SetColumnData(PierIndexType pierIdx, ColumnIndexType colIdx, const CColumnData& column)
{
   m_Check.Pier(pierIdx);
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   m_Check.Column(pierIdx, colIdx);
   Float64 d1, d2;
   column.GetColumnDimensions(&d1, &d2);
   m_Check.Positive(d1, _T("size of the column"));
   if (column.GetColumnShape() == CColumnData::cstRectangle) m_Check.Positive(d2, _T("depth of the column"));
   if (column.GetColumnHeightMeasurementType() == CColumnData::chtHeight) m_Check.Positive(column.GetColumnHeight(), _T("height of the column"));

   EditBridge(_T("Set column"), column != pPier->GetColumnData(colIdx), [&] { pPier->SetColumnData(colIdx, column); });
}

void CProjectAgentImp::SetColumnSpacing(PierIndexType pierIdx, SpacingIndexType spaceIdx, Float64 spacing)
{
   m_Check.Pier(pierIdx);
   m_Check.Column(pierIdx, spaceIdx == INVALID_INDEX ? INVALID_INDEX : spaceIdx + 1); // the column on the other side of the space
   m_Check.Positive(spacing, _T("column spacing"));
   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   EditBridge(_T("Set column spacing"), spacing != pPier->GetColumnSpacing(spaceIdx), [&] { pPier->SetColumnSpacing(spaceIdx, spacing); });
}

void CProjectAgentImp::SetColumnTransverseOffset(PierIndexType pierIdx, ColumnIndexType refColumnIdx, Float64 offset, pgsTypes::OffsetMeasurementType offsetType)
{
   m_Check.Pier(pierIdx);
   m_Check.Column(pierIdx, refColumnIdx);
   m_Check.Number(offset, _T("offset of the column"));
   RequireChoice(offsetType, { pgsTypes::omtAlignment, pgsTypes::omtBridge }, _T("offset measurement type"));

   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   ColumnIndexType oldColumnIdx;
   Float64 oldOffset;
   pgsTypes::OffsetMeasurementType oldOffsetType;
   pPier->GetTransverseOffset(&oldColumnIdx, &oldOffset, &oldOffsetType);
   EditBridge(_T("Set column offset"), refColumnIdx != oldColumnIdx || offset != oldOffset || offsetType != oldOffsetType, [&] { pPier->SetTransverseOffset(refColumnIdx, offset, offsetType); });
}

void CProjectAgentImp::SetPierDiaphragmData(PierIndexType pierIdx, pgsTypes::PierFaceType face, Float64 height, Float64 width, ConnectionLibraryEntry::DiaphragmLoadType loadType, Float64 loadLocation)
{
   m_Check.Pier(pierIdx);
   m_Check.EnumIndex(face, 2, _T("pier face"));
   m_Check.Number(height, _T("height of the diaphragm"));
   m_Check.Number(width, _T("width of the diaphragm"));
   m_Check.Number(loadLocation, _T("location of the diaphragm load"));

   // A negative size is computed. It is saved as -1, but files of old versions can have other negative sizes
   if (height < 0) height = -1;
   if (width < 0) width = -1;

   auto* pPier = m_BridgeDescription.GetPier(pierIdx);
   const bool bIsDifferent = height != pPier->GetDiaphragmHeight(face) || width != pPier->GetDiaphragmWidth(face)
      || loadType != pPier->GetDiaphragmLoadType(face) || loadLocation != pPier->GetDiaphragmLoadLocation(face);
   EditBridge(_T("Set pier diaphragm"), bIsDifferent, [&]
   {
      pPier->SetDiaphragmHeight(face, height);
      pPier->SetDiaphragmWidth(face, width);
      pPier->SetDiaphragmLoadType(face, loadType);
      pPier->SetDiaphragmLoadLocation(face, loadLocation);
   });
}

//////////////////////////////////////////////////////////////////////
// Temporary supports

void CProjectAgentImp::SetTemporarySupportOrientation(SupportIndexType tsIdx, LPCTSTR strOrientation)
{
   PRECONDITION_NOT_NULL(strOrientation);
   m_Check.TemporarySupport(tsIdx);
   RequireOrientation(strOrientation);
   auto* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   EditBridge(_T("Set temporary support orientation"), std::_tstring(strOrientation) != pTS->GetOrientation(), [&] { pTS->SetOrientation(strOrientation); });
}

void CProjectAgentImp::SetTemporarySupportConnectionGeometry(SupportIndexType tsIdx, Float64 endDist, ConnectionLibraryEntry::EndDistanceMeasurementType endDistMeasure,
                                                             Float64 bearingOffset, ConnectionLibraryEntry::BearingOffsetMeasurementType bearingOffsetMeasure)
{
   m_Check.TemporarySupport(tsIdx);
   m_Check.Number(endDist, _T("end distance"));
   m_Check.Number(bearingOffset, _T("bearing offset"));

   auto* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   const bool bIsDifferent = pTS->GetGirderEndDistance() != std::pair(endDist, endDistMeasure) || pTS->GetBearingOffset() != std::pair(bearingOffset, bearingOffsetMeasure);
   EditBridge(_T("Set temporary support connection"), bIsDifferent, [&]
   {
      pTS->SetGirderEndDistance(endDist, endDistMeasure);
      pTS->SetBearingOffset(bearingOffset, bearingOffsetMeasure);
   });
}

void CProjectAgentImp::SetTemporarySupportElevationAdjustment(SupportIndexType tsIdx, Float64 adjustment)
{
   m_Check.TemporarySupport(tsIdx);
   m_Check.Number(adjustment, _T("elevation adjustment"));
   auto* pTS = m_BridgeDescription.GetTemporarySupport(tsIdx);
   EditBridge(_T("Set temporary support elevation"), adjustment != pTS->GetElevationAdjustment(), [&] { pTS->SetElevationAdjustment(adjustment); });
}

//////////////////////////////////////////////////////////////////////
// Timeline

void CProjectAgentImp::RemoveTimelineEvent(EventIndexType eventIdx)
{
   m_Check.Event(eventIdx);
   EditBridge(_T("Remove event"), true, [&] { m_BridgeDescription.GetTimelineManager()->RemoveEventByIndex(eventIdx); });
}

void CProjectAgentImp::SetElapsedTime(EventIndexType eventIdx, Float64 days)
{
   m_Check.Event(eventIdx);
   m_Check.NotNegative(days, _T("elapsed time"));
   auto* pTimeline = m_BridgeDescription.GetTimelineManager();
   if (eventIdx + 1 == pTimeline->GetEventCount())
   {
      PGS_THROW_INPUT(InvalidValue, _T("The last event doesn't have an elapsed time, because there isn't an event after it."), { {_T("event"), eventIdx} });
   }
   const Float64 oldDays = pTimeline->GetEventByIndex(eventIdx + 1)->GetDay() - pTimeline->GetEventByIndex(eventIdx)->GetDay();
   EditBridge(_T("Set elapsed time"), days != oldDays, [&] { pTimeline->SetElapsedTime(eventIdx, days); });
}

void CProjectAgentImp::SetGeometryControlEventByIndex(EventIndexType eventIdx, pgsTypes::GeometryControlActivityType type)
{
   m_Check.Event(eventIdx);
   RequireChoice(type, { pgsTypes::gcaDisabled, pgsTypes::gcaGeometryReportingEvent, pgsTypes::gcaSpecCheckEvent, pgsTypes::gcaGeometryControlEvent }, _T("geometry control activity"));
   auto* pTimeline = m_BridgeDescription.GetTimelineManager();
   const auto oldType = pTimeline->GetEventByIndex(eventIdx)->GetGeometryControlActivity().GetGeometryControlEventType();
   EditBridge(_T("Set geometry control event"), type != oldType, [&] { pTimeline->SetGeometryControlEventByIndex(eventIdx, type); });
}

void CProjectAgentImp::SetGeometryControlEventByID(EventIDType eventID, pgsTypes::GeometryControlActivityType type)
{
   m_Check.EventID(eventID);
   SetGeometryControlEventByIndex(m_BridgeDescription.GetTimelineManager()->GetEventIndex(eventID), type);
}

void CProjectAgentImp::SetLoadRatingEventByIndex(EventIndexType eventIdx)
{
   m_Check.EventOrNone(eventIdx);
   auto* pTimeline = m_BridgeDescription.GetTimelineManager();
   EditBridge(_T("Set load rating event"), eventIdx != pTimeline->GetLoadRatingEventIndex(), [&] { pTimeline->SetLoadRatingEventByIndex(eventIdx); });
}

void CProjectAgentImp::SetLoadRatingEventByID(EventIDType eventID)
{
   m_Check.EventID(eventID);
   SetLoadRatingEventByIndex(m_BridgeDescription.GetTimelineManager()->GetEventIndex(eventID));
}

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

#include <System/IStructuredLoad.h>
#include <System/IStructuredSave.h>
#include "PsgLibLib.h"


#include <PsgLib\SpanData2.h>
#include <PsgLib\PierData2.h>
#include <PsgLib\GirderMaterial.h>
#include <PsgLib\StrandData.h>
#include <PsgLib\SegmentPTData.h>
#include <PsgLib\ShearData.h>
#include <PsgLib\LongitudinalRebarData.h>
#include <PsgLib\HandlingData.h>
#include <PsgLib\Keys.h>

#include <System\ValidationReport.h>

#include <memory>
#include <optional>

class CClosureJointData;
class CSplicedGirderData;
class CGirderSpacing2;

/*****************************************************************************
CLASS 
   CPrecastSegmentData

   Utility class for defining the input parameters for a precast segment

DESCRIPTION
   Utility class for defining the input parameters for a precast segment.
*****************************************************************************/

class PSGLIBCLASS CPrecastSegmentData
{
public:
   CPrecastSegmentData();
   CPrecastSegmentData(CSplicedGirderData* pGirder);
   CPrecastSegmentData(const CPrecastSegmentData& rOther); // copies only data, not ID or Index
   ~CPrecastSegmentData();

   // assigns all segment data including ID and Index
   CPrecastSegmentData& operator=(const CPrecastSegmentData& rOther);


   CStrandData Strands;      // number of strands, debonding and strand data
   CSegmentPTData Tendons; // plant installed post-tensioning
   CGirderMaterial Material; // concrete
   CShearData2 ShearData;    // stirrups
   CLongitudinalRebarData LongitudinalRebarData;  // mild reinforcing
   CHandlingData HandlingData; // lifting, hauling, etc

   pgsTypes::TopFlangeThickeningType TopFlangeThickeningType;
   Float64 TopFlangeThickening;

   Float64 Precamber;

   /// Temporary strands in a precambered girder must be post-tensioned. Pretensioned strands are straight between the ends of
   /// the casting bed, so they can't follow the top of a girder that is cast with a curve.
   /// @return false if there are temporary strands that are pretensioned and the girder is precambered
   bool IsTemporaryStrandUsageValid() const;

   /// Changes the temporary strands to post-tensioned immediately before lifting if they must be post-tensioned and aren't.
   /// This is for input that is read from old files, which were saved before the rule was checked everywhere. An edit that
   /// breaks the rule is refused instead, so that nothing changes without the user knowing.
   /// @return true if the usage was changed
   bool CorrectTemporaryStrandUsage();

   /// Adds the problems in the input of this segment to the report. This is what can be checked without the rest of the bridge.
   /// @param isStrengthAtTimeOfLoadingUsed see CConcreteMaterial::Validate
   void Validate(bool isStrengthAtTimeOfLoadingUsed, WBFL::System::ValidationReport& report) const;

   /// Adds the problems with parts of the segment that don't fit in its length to the report
   /// @param segmentLength length of the segment, from the layout of the bridge
   /// @param pierLocation distance from the start of the segment to the interior pier where the web is thickened, if there is one
   void ValidateLengths(Float64 segmentLength, std::optional<Float64> pierLocation, WBFL::System::ValidationReport& report) const;

   // section transition
   void SetVariationType(pgsTypes::SegmentVariationType variationType);
   pgsTypes::SegmentVariationType GetVariationType() const;
   void SetVariationParameters(pgsTypes::SegmentZoneType zone,Float64 length,Float64 height,Float64 bottomFlangeDepth);
   void GetVariationParameters(pgsTypes::SegmentZoneType zone,bool bRawValues,Float64 *length,Float64 *height,Float64 *bottomFlangeDepth) const;
   Float64 GetVariationLength(pgsTypes::SegmentZoneType zone) const;
   Float64 GetVariationHeight(pgsTypes::SegmentZoneType zone) const;
   void EnableVariableBottomFlangeDepth(bool bEnable);
   bool IsVariableBottomFlangeDepthEnabled() const;
   Float64 GetVariationBottomFlangeDepth(pgsTypes::SegmentZoneType zone) const;
   bool AreSegmentVariationsValid(Float64 segmentFramingLength) const;

   // returns the height of the segment based on the dimensions in the associated
   // library entry.
   Float64 GetBasicSegmentHeight() const;

   // End blocks (index is pgsTypes::MemberEndType enum)
   std::array<Float64, 2> EndBlockLength;
   std::array<Float64, 2> EndBlockTransitionLength;
   std::array<Float64, 2> EndBlockWidth;
   bool AreEndBlocksValid(Float64 segmentFramingLength) const;

   // Web thickening at interior pier (zero width = disabled)
   Float64 WebThickeningWidth;            // total web width at pier (0 = disabled)
   Float64 WebThickeningLength;           // full-width zone half-length from pier
   Float64 WebThickeningTransitionLength; // linear taper half-length from pier
   bool AreWebThickeningParamsValid(Float64 minDistFromPierToSegmentEnd) const;
   bool HasWebThickeningEndBlockOverlap(Float64 segmentLength, Float64 Xpier) const;

   // Copies only segment definition data. Does not copy ID or Index
   void CopySegmentData(const CPrecastSegmentData* pSegment,bool bCopyLocation);

   void SetSpans(CSpanData2* pStartSpan,CSpanData2* pEndSpan);
   void SetSpan(pgsTypes::MemberEndType endType,CSpanData2* pSpan);
   const CSpanData2* GetSpan(pgsTypes::MemberEndType endType) const;
   CSpanData2* GetSpan(pgsTypes::MemberEndType endType);

   SpanIndexType GetSpanIndex(pgsTypes::MemberEndType endType) const;

   void SetGirder(CSplicedGirderData* pGirder);
   CSplicedGirderData* GetGirder();
   const CSplicedGirderData* GetGirder() const;

   void SetClosureJoint(pgsTypes::MemberEndType endType, CClosureJointData* pClosure);
   const CClosureJointData* GetClosureJoint(pgsTypes::MemberEndType endType) const;
   CClosureJointData* GetClosureJoint(pgsTypes::MemberEndType endType);

   const CPrecastSegmentData* GetPrevSegment() const;
   const CPrecastSegmentData* GetNextSegment() const;

   // Returns the support at the start of the segment. The support could be a
   // pier or a temporary support. The support pointer is not nullptr, the other pointer is nullptr
   void GetSupport(pgsTypes::MemberEndType endType,const CPierData2** ppPier,const CTemporarySupportData** ppTS) const;
   void GetSupport(pgsTypes::MemberEndType endType,CPierData2** ppPier,CTemporarySupportData** ppTS);
   void GetStations(Float64* pStartStation,Float64* pEndStation) const;

   void GetSpacing(const CGirderSpacing2** ppStartSpacing,const CGirderSpacing2** ppEndSpacing) const;

   SegmentIndexType GetIndex() const;
   SegmentIDType GetID() const;
   CSegmentKey GetSegmentKey() const;

   void SetSlabOffset(pgsTypes::MemberEndType end, Float64 slabOffset);
   void SetSlabOffset(Float64 start, Float64 end);
   Float64 GetSlabOffset(pgsTypes::MemberEndType end,bool bRawData=false) const;
   void GetSlabOffset(Float64* pStart, Float64* pEnd,bool bRawData=false) const;

   // Returns a vector of all the piers that support this segment
   std::vector<const CPierData2*> GetPiers() const;

   // Returns a vector of all the temporary supports that support this segment
   std::vector<const CTemporarySupportData*> GetTemporarySupports() const;

   // Returns if the segment is a drop-in segment, and which end(s) is free to translate if so
   pgsTypes::DropInType IsDropIn() const;

   // Returns true if the segment is propped (supported by two hard supports and a cantilever end)
   bool IsPropped() const;


   //------------------------------------------------------------------------
   // specialized function to copy only material data or only prestressing data
   // from another
   void CopyMaterialFrom(const CPrecastSegmentData& rOther);
   void CopyPrestressingFrom(const CPrecastSegmentData& rOther);
   void CopyVariationFrom(const CPrecastSegmentData& rOther);
   void CopyLongitudinalReinforcementFrom(const CPrecastSegmentData& rOther);
   void CopyTransverseReinforcementFrom(const CPrecastSegmentData& rOther);
   void CopyHandlingFrom(const CPrecastSegmentData& rOther);

   bool operator==(const CPrecastSegmentData& rOther) const;
   bool operator!=(const CPrecastSegmentData& rOther) const;

   void Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
	void Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

   static LPCTSTR GetSegmentVariation(pgsTypes::SegmentVariationType type);

   // Haunch Depths along segment. Use directly when hilPerEach
   void SetDirectHaunchDepths(const std::vector<Float64>& HaunchDepths);
   std::vector<Float64> GetDirectHaunchDepths(bool bGetRawValue = false) const;

   // This class caches some computed data for performance (girder height is requested thousands of times)
   // The BridgeAgent needs to clear this cache when creating the bridge model
   void ClearComputedCache() const;

#if defined _DEBUG
   void AssertValid();
#endif

protected:
   void Init();
   void MakeCopy(const CPrecastSegmentData& rOther,bool bCopyIdentity,bool bCopyLocation,bool bCopyProperties);
   void MakeAssignment(const CPrecastSegmentData& rOther);
   void ResolveReferences();

   pgsTypes::SegmentZoneType MapZoneType(pgsTypes::SegmentZoneType zone) const;

   // A segment can start/end of a temporary support or a pier (hinge/roller connections only)
   // Temporary supports are accessed through the closure joint object

   // pointers to the closure joint data objects that are at the start and end of this segment.
   // use pgsTypes::MemberEndType to access the array
   std::array<CClosureJointData*,2> m_pClosure;  // weak reference, owned by CSplicedGirderData

   pgsTypes::SegmentVariationType m_VariationType;
   std::array<Float64, 4> m_VariationLength; // index is the SegmentZoneType enum
   std::array<Float64, 4> m_VariationHeight;
   std::array<Float64, 4> m_VariationBottomFlangeDepth;
   bool m_bVariableBottomFlangeDepthEnabled;

   void AdjustAdjacentSegment();
   Float64 GetSegmentHeight(bool bSegmentHeight) const;

   CSplicedGirderData* m_pGirder;
   std::array<CSpanData2*,2> m_pSpanData; // [0] is a pointer to the span where this segment starts
                                          // [1] is a pointer to the span where this segment ends
                                          // the pgsTypes::MemberEndType enum can be used to access this array
   
   SegmentIndexType m_SegmentIndex;
   void SetIndex(SegmentIndexType segIdx);

   SegmentIDType m_SegmentID;
   void SetID(SegmentIDType segID);
   
   friend CSplicedGirderData;
   std::array<SpanIndexType,2> m_SpanIdx; // contains the span index of the span that will be referenced by
                               // m_pSpanData. This value will be INVALID_INDEX with m_pSpanData is defined

   std::array<Float64, 2> m_SlabOffset{ 0.0,0.0 };

   // cache the segment height and bottom flange thickness.
   // they are computed many times and don't ever change.
   mutable bool m_bHeightComputed;
   mutable Float64 m_Height;
   mutable bool m_bBottomFlangeThicknessComputed;
   mutable Float64 m_BottomFlangeThickness;

   // Haunch depths along segment
   mutable std::vector<Float64> m_vHaunchDepths; // vector of Haunch Depths. Size is same as pgsTypes::HaunchInputDistributionType

};

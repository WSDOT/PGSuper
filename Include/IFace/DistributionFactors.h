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

#include <WbflTypes.h>
#include <Details.h>

namespace WBFL::Reporter { class Chapter; }
class IEAFDisplayUnits;

// Live load distribution factors of a girder in a span
struct LiveLoadDistributionFactors
{
   struct Factor
   {
      Float64 Controlling = 0;   // the factor that the program uses
      Float64 SingleLane = 0;    // one lane loaded, including the multiple presence factor
      Float64 MultipleLanes = 0; // two or more lanes loaded
      // All three are the same if the factors are input directly
   };

   Factor PositiveMoment;
   Factor NegativeMoment; // at the start of the span, on the ahead side of the pier
   Factor Shear;
};

/*****************************************************************************
INTERFACE
   ILiveLoadDistributionFactors

   Interface to get distribution factors

DESCRIPTION
   Interface to get distribution factors
*****************************************************************************/
// {61DC0CFA-7B2F-11d2-8854-006097C68A9C}
DEFINE_GUID(IID_ILiveLoadDistributionFactors, 
0x61dc0cfa, 0x7b2f, 0x11d2, 0x88, 0x54, 0x0, 0x60, 0x97, 0xc6, 0x8a, 0x9c);
class ILiveLoadDistributionFactors
{
public:
   // Verifies that certain curvature, stiffness, and parallelness requirements are satisfied. Must be called before computing LLDF. 
   // Returns bridge-wide range of applicability flag (LLDF_BWROA_*). Can be OR'd
   // If setting is RangeOfApplicabilityAction::Enforce, and ROA is out of range, an unwind exception is thrown.
   virtual Int32 VerifyDistributionFactorRequirements(const pgsPointOfInterest& poi) const = 0;

   // Test if ROA is exceeded. PGS::XUnwind (RefinedAnalysisRequired) is thrown if it is.
   virtual void TestRangeOfApplicability(const CSpanKey& spanKey) const = 0;

   virtual Float64 GetMomentDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls,const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetNegMomentDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetNegMomentDistFactorAtPier(PierIndexType pierIdx,GirderIndexType gdrIdx,pgsTypes::LimitState ls,pgsTypes::PierFaceType pierFace, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetShearDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls, const GDRCONFIG* pConfig = nullptr) const = 0;

   virtual Float64 GetSkewCorrectionFactorForMoment(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;
   virtual Float64 GetSkewCorrectionFactorForShear(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;

   virtual void GetDistributionFactors(const pgsPointOfInterest& poi,pgsTypes::LimitState ls,Float64* pM,Float64* nM,Float64* V,const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual void GetNegMomentDistFactorPoints(const CSpanKey& spanKey,Float64* dfPoints,IndexType* nPoints) const = 0;

   virtual void ReportDistributionFactors(const CGirderKey& girderKey,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const = 0;
   virtual void ReportReactionDistributionFactors(const CGirderKey& girderKey, WBFL::Reporter::Chapter* pChapter, bool bSubHeading) const = 0;
   virtual void Run1250Tests(const CSpanKey& spanKey,pgsTypes::LimitState ls,LPCTSTR pid,LPCTSTR bridgeId,std::_tofstream& resultsFile, std::_tofstream& poiFile) const = 0;
   virtual Uint32 GetNumberOfDesignLanes(SpanIndexType spanIdx) const = 0;
   virtual Uint32 GetNumberOfDesignLanesEx(SpanIndexType spanIdx,Float64* pDistToSection,Float64* pCurbToCurb) const = 0;
   //---------------------------------------------------------------------
   // Get all types of factors
   virtual LiveLoadDistributionFactors GetDFResults(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;

   // returns mpf(#lanes/#beams)
   virtual Float64 GetDeflectionDistFactor(const CSpanKey& spanKey) const = 0;
   virtual Float64 GetDeflectionDistFactorEx(const CSpanKey& spanKey, Float64* pMPF, Uint32* pnLanes, GirderIndexType* pnGirders) const = 0;
};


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

#include <PsgLib/PrestressLossCriteria.h>
#include <System/ValidationReport.h>
#include <functional>

class CBridgeDescription2;
class CConcreteMaterial;

/// Keeps the strength curves of the bridge's concrete fitted to the ages in the timeline.
///
/// The coefficients of a time-dependent concrete model can be fitted, so the strength curve goes through the initial strength when it is
/// needed (release of a segment, continuity of a closure joint or the deck) and through f'c at 28 days. If that age changes, a curve
/// that isn't fitted again has the initial strength at the old age. See CConcreteMaterial::RefitStrengthCurve.
///
/// Only for the time-step method. The other methods don't use the curves, and their timeline is made up.
class CStrengthCurveFitter
{
public:
   CStrengthCurveFitter(CBridgeDescription2& bridge, PrestressLossCriteria::TimeDependentConcreteModelType model) : m_Bridge(bridge), m_Model(model) {}

   /// Fits the curves of the segments to the curing times in the timeline, for a project that changes to the time-step method
   void Fit();

   /// Fits the curves again that were fitted for another age
   /// @return the number of concretes that changed
   IndexType Refit();

   /// Adds a warning for each curve that is fitted for another age. After Refit, there isn't a curve through both strengths at that age.
   void Validate(WBFL::System::ValidationReport& report) const;

private:
   CBridgeDescription2& m_Bridge;
   PrestressLossCriteria::TimeDependentConcreteModelType m_Model;

   /// Calls the function for each concrete with an age in the timeline: the concrete, the age in days, and its place for a message
   void ForEach(const std::function<void(CConcreteMaterial& concrete, Float64 age, const std::_tstring& place)>& action) const;
};

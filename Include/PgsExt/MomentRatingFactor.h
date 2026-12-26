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

#include <cfloat>

namespace PGS
{
   /// Moments smaller than this [N-m] are round off, not a capacity or a demand
   constexpr double NegligibleMoment = 0.01;

   /// Computes the moment rating factor RF = (C - D)/L (MBE 6A.4.2.1).
   ///
   /// The rating factor is
   /// - zero when the dead load is more than the capacity, whether or not there is a live load moment
   /// - DBL_MAX (infinite) when the live load moment is zero or opposite to the direction that is rated
   /// - (C - D)/L otherwise. A section without capacity has a rating factor when the dead load moment offsets the live load
   ///   moment, such as for positive moment at an interior pier.
   ///
   /// @param bPositiveMoment true when rating for positive moment. The sign of the capacity doesn't tell when the capacity is zero
   /// @param C factored capacity (negative for negative moment)
   /// @param D sum of the factored dead load, time dependent and secondary moments
   /// @param L factored live load moment
   inline double ComputeMomentRatingFactor(bool bPositiveMoment, double C, double D, double L)
   {
      const double direction = (bPositiveMoment ? 1.0 : -1.0);
      const double remaining_capacity = direction*(C - D);
      const double live_load = direction*L;

      if (remaining_capacity < -NegligibleMoment) return 0.0;
      if (live_load < NegligibleMoment) return DBL_MAX;
      return (remaining_capacity < NegligibleMoment ? 0.0 : remaining_capacity/live_load);
   }
}

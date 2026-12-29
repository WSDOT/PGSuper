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

#include <PGSuperTypes.h>

/// @brief The harped strand offsets that a girder library entry lets the engineer adjust
struct AdjustableStrandOffsets
{
   bool End = false;          ///< harped strands at the ends of the girder
   bool HarpingPoint = false; ///< harped strands at the harping points
   bool Straight = false;     ///< adjustable strands that are used as straight strands
};

/// @brief True if the points of interest for debonding and prestress transfer are added after all others of the segment, false if they are added before
///
/// The order matters where debonding or transfer ends exactly at an abrupt section change, such as an end block. There are two points of interest
/// at a section change, one on its left face and one on its right face, and the debond point becomes part of one of them:
/// - Debond points first: the section change becomes part of the debond point. The girder factories add the face on the end block side first, so
///   the debond point has the section of the end block at both ends of the girder.
/// - Debond points last: the debond point becomes part of the left face at both ends. That is the end block at the start of the girder, but the
///   section beyond the end block at its end. The two ends of a symmetric girder are not treated alike.
///
/// The equivalent prestress loads use the section at the debond point, so camber depends on the order.
///
/// PGSuper always had both orders, by accident: the calculation of a strand offset needs the girder height at some points of interest, and asking
/// for them created them. The rule is kept because results depend on it. Using the end block at both ends for all girders would be more consistent,
/// but changes the results of voided slabs and similar girders, so that is a decision for the engineers.
bool AreStrandPointsOfInterestLast(pgsTypes::StrandDefinitionType strandDefinition, pgsTypes::AdjustableStrandType strandType, const AdjustableStrandOffsets& adjustable);

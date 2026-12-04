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
#include "Utilities.h"
#include <PsgLib/PierData2.h>

bool ValidateBearingLineGirderSpacing(const CPierData2& pier)
{
   if (!pier.IsBoundaryPier())
      return true;

   for (auto face : { pgsTypes::Back, pgsTypes::Ahead })
   {
      if (!pier.GetSpan(face) ||
          pier.GetGirderSpacing(face)->GetMeasurementLocation() != pgsTypes::AtCenterlineBearing ||
          pier.GetBearingOffset(face, true).second != ConnectionLibraryEntry::BearingOffsetMeasurementType::AlongGirder)
      {
         continue;
      }

      CString message;
      message.Format(
         _T("%s (%s side)\n\n")
         _T("The bearing offset cannot be measured along the girder when girder spacing is measured at the centerline of bearing. ")
         _T("For nonparallel girders, the bearing points may not lie on a common bearing line.\n\n")
         _T("Measure the bearing offset normal to the pier or abutment line, or measure girder spacing at the pier or abutment line."),
         LABEL_PIER_EX(pier.IsAbutment(), pier.GetIndex()), face == pgsTypes::Back ? _T("Back") : _T("Ahead"));
      AfxMessageBox(message, MB_OK | MB_ICONEXCLAMATION);
      return false;
   }

   return true;
}



pgsTypes::SupportedBeamSpacing ToggleGirderSpacingType(pgsTypes::SupportedBeamSpacing spacing)
{
   if ( spacing == pgsTypes::sbsUniform )      // uniform to general
      spacing = pgsTypes::sbsGeneral; 
   else if ( spacing == pgsTypes::sbsGeneral ) // general to uniform
      spacing = pgsTypes::sbsUniform;
   else if ( spacing == pgsTypes::sbsUniformAdjacent ) // uniform adjacent to general adjacent
      spacing = pgsTypes::sbsGeneralAdjacent;
   else if ( spacing == pgsTypes::sbsGeneralAdjacent ) // general adjacent to uniform adjacent
      spacing = pgsTypes::sbsUniformAdjacent;
   else if (spacing == pgsTypes::sbsUniformAdjacentWithTopWidth) // uniform adjacent to general adjacent with top width
      spacing = pgsTypes::sbsGeneralAdjacentWithTopWidth;
   else if (spacing == pgsTypes::sbsGeneralAdjacentWithTopWidth) // general adjacent to uniform adjacent with top width
      spacing = pgsTypes::sbsUniformAdjacentWithTopWidth;
   else
      ATLASSERT(false); // is there a new spacing type???

   return spacing;
}


CString GetSlabOffsetTypeAsString(pgsTypes::SlabOffsetType type, BOOL bIsPGSuper)
{
   if (type == pgsTypes::sotBridge)
   {
      return _T("Define single slab offset for entire Bridge");
   }
   else if (type == pgsTypes::sotBearingLine)
   {
      return bIsPGSuper ? _T("Define unique slab offsets for each Pier") : _T("Define unique slab offsets for each segment bearing line");
   }
   else if (type == pgsTypes::sotSegment)
   {
      return bIsPGSuper ? _T("Define unique slab offsets for each Girder") : _T("Define unique slab offset at every segment end");
   }
   else
   {
      ATLASSERT(0);
      return _T("Error, bad haunch type");
   }
}

CString GetAssumedExcessCamberTypeAsString(pgsTypes::AssumedExcessCamberType type)
{
   if (type == pgsTypes::aecBridge)
   {
      return _T("Define single Assumed Excess Camber for entire Bridge");
   }
   else if (type == pgsTypes::aecSpan)
   {
      return _T("Define unique Assumed Excess Cambers for each Span");
   }
   else if (type == pgsTypes::aecGirder)
   {
      return _T("Define unique Assumed Excess Cambers for each Girder");
   }
   else
   {
      ATLASSERT(0);
      return _T("Error, bad camber type");
   }
}
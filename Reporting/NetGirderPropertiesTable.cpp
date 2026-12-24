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

#include "StdAfx.h"
#include <Reporting\NetGirderPropertiesTable.h>
#include <Reporting\ReportNotes.h>

#include <IFace/Tools.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <PgsExt\ReportPointOfInterest.h>
#include <PsgLib\BridgeDescription2.h>


#include <sstream>

using namespace WBFL::Reporter;


/****************************************************************************
CLASS
   CNetGirderPropertiesTable
****************************************************************************/

CNetGirderPropertiesTable::CNetGirderPropertiesTable()
{
}

CNetGirderPropertiesTable::~CNetGirderPropertiesTable()
{
}

Table* CNetGirderPropertiesTable::Build(std::shared_ptr<WBFL::EAF::Broker> pBroker,
                                            const CSegmentKey& segmentKey,
                                            IntervalIndexType intervalIdx,
                                            std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   USES_CONVERSION;
   GET_IFACE2(pBroker,IIntervals,pIntervals);

   IntervalIndexType erectionIntervalIdx = pIntervals->GetErectSegmentInterval(segmentKey);

   std::_tostringstream os;
   os << "Interval " << LABEL_INTERVAL(intervalIdx) << _T(" : ") << pIntervals->GetDescription(intervalIdx) << _T("; for ") << pgsGirderLabel::GetSegmentLabel(segmentKey);

   Table* xs_table = StyleManager::CreateDefaultTable(9,os.str().c_str());
   xs_table->SetNumberOfHeaderRows(2);

   if ( segmentKey.groupIndex == ALL_GROUPS )
   {
      xs_table->SetColumnStyle(0,StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      xs_table->SetStripeRowColumnStyle(0,StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      xs_table->SetColumnStyle(1,StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      xs_table->SetStripeRowColumnStyle(1,StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));
   }

   // Setup column headers
   ColumnIndexType col = 0;
   xs_table->SetRowSpan(0,col,2);
   (*xs_table)(0,col++) << COLHDR(RPT_GDR_END_LOCATION, LengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );

   xs_table->SetColumnSpan(0,col,4);
   (*xs_table)(0,col) << _T("Girder");
   (*xs_table)(1,col++) << COLHDR(_T("Area"),           AreaUnitTag,    pDisplayUnits->GetAreaUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_IX,               Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_YTOP_GIRDER,             LengthUnitTag,  pDisplayUnits->GetComponentDimUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_YBOT_GIRDER, LengthUnitTag,  pDisplayUnits->GetComponentDimUnit() );

   xs_table->SetColumnSpan(0,col,4);
   (*xs_table)(0,col) << _T("Deck");
   (*xs_table)(1,col++) << COLHDR(_T("Area"),           AreaUnitTag,    pDisplayUnits->GetAreaUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_IX,               Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_YTOP_DECK,             LengthUnitTag,  pDisplayUnits->GetComponentDimUnit() );
   (*xs_table)(1,col++) << COLHDR(RPT_YBOT_DECK, LengthUnitTag,  pDisplayUnits->GetComponentDimUnit() );

   INIT_UV_PROTOTYPE( rptPointOfInterest, location, pDisplayUnits->GetSpanLengthUnit(),      false );
   INIT_UV_PROTOTYPE( LengthUnitValue,        l1,       pDisplayUnits->GetComponentDimUnit(),    false );
   INIT_UV_PROTOTYPE( AreaUnitValue,          l2,       pDisplayUnits->GetAreaUnit(),            false );
   INIT_UV_PROTOTYPE( Length4UnitValue,       l4,       pDisplayUnits->GetMomentOfInertiaUnit(), false );

   // Get the interface pointers we need
   GET_IFACE2(pBroker,IPointOfInterest,pIPoi);
   GET_IFACE2(pBroker,ISectionProperties,pSectProp);

   PoiAttributeType poiRefAttribute = (intervalIdx < erectionIntervalIdx ? POI_RELEASED_SEGMENT : POI_ERECTED_SEGMENT);
   PoiList vPoi;
   pIPoi->GetPointsOfInterest(segmentKey, poiRefAttribute, &vPoi);

   RowIndexType row = xs_table->GetNumberOfHeaderRows();

   for (const pgsPointOfInterest& poi : vPoi)
   {
      col = 0;

      (*xs_table)(row,col++) << location.SetValue( poiRefAttribute, poi );

      (*xs_table)(row,col++) << l2.SetValue(pSectProp->GetNetAg(intervalIdx,poi));
      (*xs_table)(row,col++) << l4.SetValue(pSectProp->GetNetIxx(intervalIdx,poi));
      (*xs_table)(row,col++) << l1.SetValue(pSectProp->GetNetYtg(intervalIdx,poi));
      (*xs_table)(row,col++) << l1.SetValue(pSectProp->GetNetYbg(intervalIdx,poi));

      (*xs_table)(row,col++) << l2.SetValue(pSectProp->GetNetAd(intervalIdx,poi));
      (*xs_table)(row,col++) << l4.SetValue(pSectProp->GetNetId(intervalIdx,poi));
      (*xs_table)(row,col++) << l1.SetValue(pSectProp->GetNetYtd(intervalIdx,poi));
      (*xs_table)(row,col++) << l1.SetValue(pSectProp->GetNetYbd(intervalIdx,poi));

      row++;
   }

   return xs_table;
}

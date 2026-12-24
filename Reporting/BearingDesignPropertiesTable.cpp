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
#include <Reporting\BearingDesignPropertiesTable.h>
#include <Reporting\ProductMomentsTable.h>
#include <Reporting\ReactionInterfaceAdapters.h>
#include <IFace\BearingDesignParameters.h>

#include <IFace\Bridge.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Project.h>
#include <IFace\RatingSpecification.h>

using namespace WBFL::Reporter;



Table* CBearingDesignPropertiesTable::BuildBearingDesignPropertiesTable(std::shared_ptr<WBFL::EAF::Broker> pBroker, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
    INIT_UV_PROTOTYPE(StressUnitValue, Reaction, pDisplayUnits->GetStressUnit(), false);

    ColumnIndexType nCols = 3;


    GET_IFACE2(pBroker, IBearingDesignParameters, pBearingDesignParameters);
    DESIGNPROPERTIES details;
    pBearingDesignParameters->GetBearingDesignProperties(&details);


    CString label = _T("Bearing Design Properties");
    Table* p_table = StyleManager::CreateDefaultTable(nCols, label);

    p_table->SetColumnStyle(0, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
    p_table->SetStripeRowColumnStyle(0, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

    ColumnIndexType col = 0;
    p_table->SetNumberOfHeaderRows(2);
    p_table->SetRowSpan(0, col, 2);
    (*p_table)(0, col++) << _T("");
    p_table->SetRowSpan(0, col, 2);
    (*p_table)(0, col++) << COLHDR(Sub2(_T("F"), _T("y")),
        StressUnitTag, pDisplayUnits->GetStressUnit());
    p_table->SetRowSpan(0, col, 2);
    (*p_table)(0, col++) << COLHDR(Sub2(_T("") << symbol(DELTA) << _T("F"), _T("TH")),
        StressUnitTag, pDisplayUnits->GetStressUnit());


    col = 0;
    (*p_table)(2, col++) << _T("Design Value");
    (*p_table)(2, col++) << Reaction.SetValue(details.Fy);
    (*p_table)(2, col++) << Reaction.SetValue(details.Fth);


    return p_table;

}

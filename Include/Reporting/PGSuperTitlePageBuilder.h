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

#include <Reporting\ReportingExp.h>
#include <ReportManager\TitlePageBuilder.h>

/// @brief 
class REPORTINGCLASS CPGSuperTitlePageBuilder :
   public WBFL::ReportMgr::TitlePageBuilder
{
public:
   CPGSuperTitlePageBuilder(std::weak_ptr<WBFL::EAF::Broker> pBroker,LPCTSTR strTitle,bool bFullVersion=true, bool bPageBreakAfter=true);
   CPGSuperTitlePageBuilder(const CPGSuperTitlePageBuilder& other);
   ~CPGSuperTitlePageBuilder(void);

   virtual WBFL::Reporter::Chapter* Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec) const override;
   virtual bool NeedsUpdate(const std::shared_ptr<const WBFL::ReportMgr::ReportHint>& pHint,const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec) const override;

   virtual std::unique_ptr<WBFL::ReportMgr::TitlePageBuilder> Clone() const;

protected:
   std::weak_ptr<WBFL::EAF::Broker> m_pBroker;
   bool m_bFullVersion;
   bool m_bPageBreakAfter;
};

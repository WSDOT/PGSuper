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

// TxDOTAgentImp.cpp : Implementation of CTxDOTAgentImp

#include "stdafx.h"
#include "TxDOTAgentImp.h"

#include <EAF/EAFStatusCenter.h>
#include <EAF/EAFReportManager.h>
#include <IFace\Project.h>
#include <IFace\DocumentType.h>
#include <IFace\Artifact.h>
#include <IFace\Test1250.h>
#include <IFace\GirderHandling.h>

#include <PsgLib\BridgeDescription2.h>
#include <PgsExt\DesignConfigUtil.h>

#include <EAF/AutoProgress.h>
#include <EAF\EAFApp.h>
#include <EAF\EAFUtilities.h>
#include <EAF\EAFCommandLineBoundary.h>

#include <MfcTools\XUnwind.h>

#include <Reporting\PGSuperTitlePageBuilder.h>
#include <Reporting\SpanGirderReportSpecificationBuilder.h>
#include <Reporting\SpecCheckSummaryChapterBuilder.h>
#include <Reporting\LoadingDetailsChapterBuilder.h>
#include <Reporting\LiveLoadDetailsChapterBuilder.h>
#include <Reporting\UserDefinedLoadsChapterBuilder.h>
#include <Reporting\SectPropChapterBuilder.h>
#include <Reporting\BearingSeatElevationsChapterBuilder2.h>

#include "TexasIBNSChapterBuilder.h"
#include "TexasGirderSummaryChapterBuilder.h"
#include "TexasPrestressSummaryChapterBuilder.h"
#include "TexasCamberAndDeflectionChapterBuilder.h"
#include "TexasStressChecksChapterBuilder.h"
#include "TexasMomentCapacityChapterBuilder.h"
#include "TexasShearChapterBuilder.h"
#include "TexasLoadRatingSummaryChapterBuilder.h"
#include "TOGATitlePageBuilder.h"

#include "TxDOTOptionalDesignSummaryChapterBuilder.h"
#include "TogaStressChecksChapterBuilder.h"
#include "TogaSpecCheckSummaryChapterBuilder.h"
#include "TogaCamberAndDeflectionChapterBuilder.h"
#include "TogaLongSectionChapterBuilder.h"
#include "TexasHaunchChapterBuilder.h"

#include "TxDOTCadWriter.h"
#include "TOGATestFileWriter.h"

static bool CreateTxDOTFileNames(const CString& output, CString* pErrFileName)
{
   CString tmp(output);
   tmp.MakeLower();
   int loc = tmp.Find(_T("."),0);
   if (loc>0)
   {
      CString basename = output.Left(loc);
      *pErrFileName = basename + _T(".err");
      return true;
   }
   else
   {
      *pErrFileName = output + _T(".err");

      return false;
   }
}




bool CTxDOTAgentImp::RegisterInterfaces()
{
   EAF_AGENT_REGISTER_INTERFACES;
   return true;
}

bool CTxDOTAgentImp::Init()
{
   EAF_AGENT_INIT;
   m_pBroker->AddMappedCLSID(CComBSTR("{360F7694-BE5B-4E97-864F-EF3575689C6E}"), CComBSTR("{3700B253-8489-457C-8A6D-D174F95C457C}"));

   // The reports are for girders with one segment. They look for the middle of the span in every segment, and a segment of a
   // spliced girder doesn't always have it. PGSplice doesn't have these reports (WSDOT, 2026-12-30).
   GET_IFACE(IDocumentType,pDocType);
   if (!pDocType->IsPGSuperDocument())
   {
      return true;
   }

   // Register our reports
   GET_IFACE(IEAFReportManager,pRptMgr);

   //
   // Create report spec builders
   //

   std::shared_ptr<WBFL::ReportMgr::ReportSpecificationBuilder> pGirderRptSpecBuilder( std::make_shared<CGirderReportSpecificationBuilder>(m_pBroker,CGirderKey(0,0)) );
   std::shared_ptr<WBFL::ReportMgr::ReportSpecificationBuilder> pMultiGirderRptSpecBuilder( std::make_shared<CMultiGirderReportSpecificationBuilder>(m_pBroker) );
   std::shared_ptr<WBFL::ReportMgr::ReportSpecificationBuilder> pMultiViewRptSpecBuilder( std::make_shared<CMultiViewSpanGirderReportSpecificationBuilder>(m_pBroker) );


   // Texas Girder Schedule - use compacted title page
   std::shared_ptr<WBFL::ReportMgr::ReportBuilder> pRptBuilder(std::make_shared<WBFL::ReportMgr::ReportBuilder>(_T("TxDOT Girder Schedule Report")));
#if defined _DEBUG || defined _BETA_VERSION
   pRptBuilder->IncludeTimingChapter();
#endif
   pRptBuilder->SetTitlePageBuilder( std::shared_ptr<WBFL::ReportMgr::TitlePageBuilder>(std::make_shared<CPGSuperTitlePageBuilder>(m_pBroker,pRptBuilder->GetName(),false,false)) );
   pRptBuilder->SetReportSpecificationBuilder( pMultiGirderRptSpecBuilder );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasIBNSChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasCamberAndDeflectionChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasHaunchChapterBuilder>()) );
   VERIFY(pRptMgr->AddReportBuilder( pRptBuilder ));

   // Texas Summary report - short
   pRptBuilder = std::make_shared<WBFL::ReportMgr::ReportBuilder>(_T("TxDOT Summary Report (Short Form)"));
#if defined _DEBUG || defined _BETA_VERSION
   pRptBuilder->IncludeTimingChapter();
#endif
   pRptBuilder->SetTitlePageBuilder( std::shared_ptr<WBFL::ReportMgr::TitlePageBuilder>(std::make_shared<CPGSuperTitlePageBuilder>(m_pBroker,pRptBuilder->GetName(), false,false)) );
   pRptBuilder->SetReportSpecificationBuilder( pMultiViewRptSpecBuilder );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CSpecCheckSummaryChapterBuilder>(true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasGirderSummaryChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CLoadingDetailsChapterBuilder>(true,true,false,true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CLiveLoadDetailsChapterBuilder>(true,false)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CUserDefinedLoadsChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasCamberAndDeflectionChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasHaunchChapterBuilder>()) );
//   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CBearingDeductChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasLoadRatingSummaryChapterBuilder>(false)) );
   VERIFY(pRptMgr->AddReportBuilder( pRptBuilder ));

   // Texas Summary report - long form
   pRptBuilder = std::make_shared<WBFL::ReportMgr::ReportBuilder>(_T("TxDOT Summary Report (Long Form)"));
#if defined _DEBUG || defined _BETA_VERSION
   pRptBuilder->IncludeTimingChapter();
#endif
   pRptBuilder->SetTitlePageBuilder( std::shared_ptr<WBFL::ReportMgr::TitlePageBuilder>(std::make_shared<CPGSuperTitlePageBuilder>(m_pBroker,pRptBuilder->GetName(),true,false)) );
   pRptBuilder->SetReportSpecificationBuilder( pMultiViewRptSpecBuilder );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CSpecCheckSummaryChapterBuilder>(true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasGirderSummaryChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CLoadingDetailsChapterBuilder>(true,true,false,true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CLiveLoadDetailsChapterBuilder>(true,false)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CUserDefinedLoadsChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasCamberAndDeflectionChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasHaunchChapterBuilder>()) );
//   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CBearingDeductChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasPrestressSummaryChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasStressChecksChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasMomentCapacityChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasShearChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasLoadRatingSummaryChapterBuilder>(false)) );
   VERIFY(pRptMgr->AddReportBuilder( pRptBuilder ));

   // TOGA Long Form
   pRptBuilder = std::make_shared<WBFL::ReportMgr::ReportBuilder>(_T("TxDOT Optional Girder Analysis (TOGA) - Long Report"),true);
#if defined _DEBUG || defined _BETA_VERSION
   pRptBuilder->IncludeTimingChapter();
#endif
   pRptBuilder->SetTitlePageBuilder( std::shared_ptr<WBFL::ReportMgr::TitlePageBuilder>(std::make_shared<CTOGATitlePageBuilder>(m_pBroker,pRptBuilder->GetName(),false)) );
   pRptBuilder->SetReportSpecificationBuilder( pGirderRptSpecBuilder );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTogaSpecCheckSummaryChapterBuilder>(true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTxDOTOptionalDesignSummaryChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTogaLongSectionChapterBuilder>()) );
//   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CSectPropChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CSectPropChapterBuilder>(true,true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CLoadingDetailsChapterBuilder>(true,true,false,true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CUserDefinedLoadsChapterBuilder>(true,true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasPrestressSummaryChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTogaCamberAndDeflectionChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasHaunchChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTogaStressChecksChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasMomentCapacityChapterBuilder>()) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTexasShearChapterBuilder>()) );
   VERIFY(pRptMgr->AddReportBuilder( pRptBuilder ));

   // TOGA Short Form
   pRptBuilder = std::make_shared<WBFL::ReportMgr::ReportBuilder>(_T("TxDOT Optional Girder Analysis (TOGA) - Short Report"),true);
#if defined _DEBUG || defined _BETA_VERSION
   pRptBuilder->IncludeTimingChapter();
#endif
   pRptBuilder->SetTitlePageBuilder( std::shared_ptr<WBFL::ReportMgr::TitlePageBuilder>(std::make_shared<CTOGATitlePageBuilder>(m_pBroker,pRptBuilder->GetName(),false)) );
   pRptBuilder->SetReportSpecificationBuilder( pGirderRptSpecBuilder );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTogaSpecCheckSummaryChapterBuilder>(true)) );
   pRptBuilder->AddChapterBuilder( std::shared_ptr<WBFL::ReportMgr::ChapterBuilder>(std::make_shared<CTxDOTOptionalDesignSummaryChapterBuilder>()) );
   VERIFY(pRptMgr->AddReportBuilder( pRptBuilder ));

   return true;
}

CLSID CTxDOTAgentImp::GetCLSID() const
{
   return CLSID_TxDOTAgent;
}

bool CTxDOTAgentImp::Reset()
{
   EAF_AGENT_RESET;
   return true;
}

bool CTxDOTAgentImp::ShutDown()
{
   EAF_AGENT_SHUTDOWN;
   return true;
}


/////////////////////////////////////////////////////////////////////////////
// IEAFProcessCommandLine
BOOL CTxDOTAgentImp::ProcessCommandLineOptions(CEAFCommandLineInfo& cmdInfo)
{
   // cmdInfo is the command line information from the application. The application
   // doesn't know about this plug-in at the time the command line parameters are parsed
   //
   // Re-parse the parameters with our own command line information object
   CTxDOTCommandLineInfo txCmdInfo;

   EAFGetApp()->ParseCommandLine(txCmdInfo);

   // Only claim the command line if it is our command. Other agents and extensions
   // have their own command lines (e.g. ones that start with a file name) that we must not claim.
   if (!txCmdInfo.m_DoTogaTest)
      return FALSE;

   cmdInfo = txCmdInfo;

   if (!txCmdInfo.m_bError)
      ProcessTOGAReport(txCmdInfo);

   return TRUE; // our command line, the application reports any error
}

void CTxDOTAgentImp::ProcessTOGAReport(const CTxDOTCommandLineInfo& rCmdInfo)
{
   USES_CONVERSION;

   ASSERT(rCmdInfo.m_DoTogaTest);

   CString errfile;
   CreateTxDOTFileNames(rCmdInfo.m_TxOutputFile, &errfile);

   // A failure goes to the .err file (and the log), and the command-line run fails (EAFCommandLineBoundary.h)
   CString strHeader(_T("Error running TOGA report for input file: ") + rCmdInfo.m_strFileName);
   WBFL::EAF::CommandLine::Run((LPCTSTR)errfile, (LPCTSTR)strHeader, _T("TOGA report"), [&]
      {
         if ( !DoTOGAReport(rCmdInfo.m_TxOutputFile, rCmdInfo) )
         {
            CString msg = CString(_T("Error - Running test on file"))+rCmdInfo.m_strFileName;
            ::AfxMessageBox(msg);
         }
      });
}

bool CTxDOTAgentImp::DoTOGAReport(const CString& outputFileName, const CTxDOTCommandLineInfo& rCmdInfo)
{
   // Called from the command line processing in the Application object

   // Open/create the specified output file 
   FILE	*fp;
   errno_t result;
   if (rCmdInfo.m_DoAppendToFile)
   {
      result = _tfopen_s(&fp, LPCTSTR (outputFileName), _T("a+"));
   }
   else
   {
      result = _tfopen_s(&fp, LPCTSTR (outputFileName), _T("w+"));
   }

   if (result != 0 || fp == nullptr)
   {
      CString errfile;
      CreateTxDOTFileNames(rCmdInfo.m_TxOutputFile, &errfile);
      std::_tofstream err_file(errfile);
      err_file<<_T("Error: Output file could not be Created.")<<std::endl;
	   return false;
   }

   GET_IFACE(IEAFProgress,pProgress);
   WBFL::EAF::AutoProgress ap(pProgress);

   // Write data to file
   if (CAD_SUCCESS != TxDOT_WriteTOGAReportToFile(fp, this->m_pBroker))
   {
      CString errfile;
      CreateTxDOTFileNames(rCmdInfo.m_TxOutputFile, &errfile);
      std::_tofstream err_file(errfile);
      err_file <<_T("Warning: An error occurred while writing to File")<<std::endl;
      return false;
   }

   // Close the open text file 
   fclose (fp);

   return true;
}

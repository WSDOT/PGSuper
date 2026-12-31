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
#include "PGSuperDocProxyAgent.h"
#include <EAF\EAFInputWindows.h>
#include <PgsExt\DistributionFactorStatus.h>
#include <PgsExt\InputStatus.h>
#include "PGSuperDoc.h"
#include "PGSpliceDoc.h"

#include "PGSuperPluginApp.h"
#include "PGSplicePluginApp.h"

#include "resource.h"

#include <IFace\Project.h>
#include <EAF/EAFStatusCenter.h>
#include <IFace\Bridge.h>
#include <EAF\EAFUIIntegration.h>

#include <PsgLib\BridgeDescription2.h>
#include "PGSuperApp.h"
#include "Hints.h"

#include <EAF\TxnManager.h>

#include <psgLib\psgLib.h>

#include "ChildFrm.h"
#include <PsgLib\LibChildFrm.h>

#include "BridgeModelViewChildFrame.h"
#include "BridgePlanView.h"

#include "EditLoadsChildFrm.h"
#include "EditLoadsView.h"

#include "GirderModelChildFrame.h"
#include "GirderModelElevationView.h"

#include "ReportViewChildFrame.h"
#include "ReportView.h"

#include "GraphViewChildFrame.h"
#include "GraphView.h"

#include <BridgeModelViewController.h>
#include <GirderModelViewController.h>
#include <LoadsViewController.h>


/****************************************************************************
CLASS
   CPGSuperDocProxyAgent
****************************************************************************/

CPGSuperDocProxyAgent::CPGSuperDocProxyAgent(CPGSDocBase* pDoc) :
   m_pMyDocument(pDoc)
{
   m_EventHoldCount = 0;
   m_StdToolBarID = -1;
   m_LibToolBarID = -1;
   m_HelpToolBarID = -1;

   m_BridgeModelEditorViewKey = -1;
   m_GirderModelEditorViewKey = -1;
   m_LibraryEditorViewKey = -1;
   m_ReportViewKey = -1;
   m_GraphingViewKey = -1;
   m_LoadsViewKey = -1;
}

CPGSuperDocProxyAgent::~CPGSuperDocProxyAgent()
{
}

void CPGSuperDocProxyAgent::CreateStatusBar()
{
   CEAFMainFrame* pFrame = EAFGetMainFrame();
   CPGSuperStatusBar* pStatusBar = new CPGSuperStatusBar();
   pStatusBar->Create(pFrame);
   pFrame->SetStatusBar(pStatusBar);

   m_pMyDocument->UpdateAnalysisTypeStatusIndicator();
   m_pMyDocument->UpdateProjectCriteriaIndicator();
   m_pMyDocument->SetModifiedFlag(m_pMyDocument->IsModified());
   m_pMyDocument->EnableAutoCalc(m_pMyDocument->IsAutoCalcEnabled());
}

void CPGSuperDocProxyAgent::ResetStatusBar()
{
   CEAFMainFrame* pFrame = EAFGetMainFrame();
   pFrame->SetStatusBar(nullptr);
}

void CPGSuperDocProxyAgent::CreateAcceleratorKeys()
{
   m_pMyDocument->CreateAcceleratorKeys();
}

void CPGSuperDocProxyAgent::RemoveAcceleratorKeys()
{
   m_pMyDocument->RemoveAcceleratorKeys();
}

void CPGSuperDocProxyAgent::CreateToolBars()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   GET_IFACE(IEAFToolbars,pToolBars);

   m_StdToolBarID = pToolBars->CreateToolBar(_T("Standard"));
   auto pToolBar = pToolBars->GetToolBar(m_StdToolBarID);
   pToolBar->LoadToolBar(m_pMyDocument->GetStandardToolbarResourceID(),nullptr); // don't use a command callback because these commands are handled by 
                                               // the standard MFC message routing

   // Add a drop-down arrow to the Open and Report buttons
   pToolBar->CreateDropDownButton(ID_FILE_OPEN,   nullptr,BTNS_DROPDOWN);
   pToolBar->CreateDropDownButton(ID_VIEW_GRAPHS, nullptr,BTNS_WHOLEDROPDOWN);
   pToolBar->CreateDropDownButton(ID_VIEW_REPORTS,nullptr,BTNS_WHOLEDROPDOWN);

   pToolBar->CreateDropDownButton(ID_COPY_GIRDER_PROPS,nullptr,BTNS_WHOLEDROPDOWN);
   pToolBar->CreateDropDownButton(ID_COPY_PIER_PROPS,nullptr,BTNS_WHOLEDROPDOWN);
   pToolBar->CreateDropDownButton(ID_COPY_TEMPSUPPORT_PROPS,nullptr,BTNS_WHOLEDROPDOWN);

   m_LibToolBarID = pToolBars->CreateToolBar(_T("Library"));
   pToolBar = pToolBars->GetToolBar(m_LibToolBarID);
   pToolBar->LoadToolBar(IDR_LIBTOOLBAR,nullptr);

   m_HelpToolBarID = pToolBars->CreateToolBar(_T("Help"));
   pToolBar = pToolBars->GetToolBar(m_HelpToolBarID);
   pToolBar->LoadToolBar(IDR_HELPTOOLBAR,nullptr);

   OnStatusChanged(); // set the status items
}

void CPGSuperDocProxyAgent::RemoveToolBars()
{
   GET_IFACE(IEAFToolbars,pToolBars);
   pToolBars->DestroyToolBar(m_StdToolBarID);
   pToolBars->DestroyToolBar(m_LibToolBarID);
   pToolBars->DestroyToolBar(m_HelpToolBarID);
}

void CPGSuperDocProxyAgent::RegisterViews()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   CEAFDocTemplate* pTemplate = (CEAFDocTemplate*)(m_pMyDocument->GetDocTemplate());
   auto pluginApp = pTemplate->GetPluginApp();

   HMENU hMenu = pluginApp->GetSharedMenuHandle();

   // Register all secondary views that are associated with our document type
   // TODO: After the menu and command extensions can be made, the agents that are responsible
   // for the views below will register them. For example, the analysis results view is the
   // responsibility of the analysis results agent, so that view's implementation will move
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   m_BridgeModelEditorViewKey = pViewReg->RegisterView(IDR_BRIDGEMODELEDITOR, nullptr, RUNTIME_CLASS(CBridgeModelViewChildFrame), RUNTIME_CLASS(CBridgePlanView),           hMenu, 1);
   m_GirderModelEditorViewKey = pViewReg->RegisterView(IDR_GIRDERMODELEDITOR, nullptr, RUNTIME_CLASS(CGirderModelChildFrame),     RUNTIME_CLASS(CGirderModelElevationView), hMenu, -1); // unlimited number of reports
   m_LibraryEditorViewKey     = pViewReg->RegisterView(IDR_LIBRARYEDITOR,     nullptr, RUNTIME_CLASS(CLibChildFrame),             RUNTIME_CLASS(CLibraryEditorView),        hMenu, 1);
   m_ReportViewKey            = pViewReg->RegisterView(IDR_REPORT,            nullptr, RUNTIME_CLASS(CReportViewChildFrame),      RUNTIME_CLASS(CPGSuperReportView),        hMenu, -1); // unlimited number of reports
   m_GraphingViewKey          = pViewReg->RegisterView(IDR_GRAPHING,          nullptr, RUNTIME_CLASS(CGraphViewChildFrame),        RUNTIME_CLASS(CGraphView),            hMenu, -1); // unlimited number of reports
   m_LoadsViewKey             = pViewReg->RegisterView(IDR_EDITLOADS,         nullptr, RUNTIME_CLASS(CEditLoadsChildFrame),       RUNTIME_CLASS(CEditLoadsView),            hMenu, 1);
}

void CPGSuperDocProxyAgent::UnregisterViews()
{
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   pViewReg->RemoveView(m_BridgeModelEditorViewKey);
   pViewReg->RemoveView(m_GirderModelEditorViewKey);
   pViewReg->RemoveView(m_LibraryEditorViewKey);
   pViewReg->RemoveView(m_ReportViewKey);
   pViewReg->RemoveView(m_GraphingViewKey);
   pViewReg->RemoveView(m_LoadsViewKey);
}

void CPGSuperDocProxyAgent::AdviseEventSinks()
{
   m_BridgeDescCookie = REGISTER_EVENT_SINK(IBridgeDescriptionEventSink);
   m_EnvironmentCookie = REGISTER_EVENT_SINK(IEnvironmentEventSink);
   m_ProjectPropertiesCookie = REGISTER_EVENT_SINK(IProjectPropertiesEventSink);
   m_DisplayUnitsCookie = REGISTER_EVENT_SINK(IEAFDisplayUnitsEventSink);
   m_SpecificationCookie = REGISTER_EVENT_SINK(ISpecificationEventSink);
   m_RatingSpecificationCookie = REGISTER_EVENT_SINK(IRatingSpecificationEventSink);
   m_LibraryConflictGuiCookie = REGISTER_EVENT_SINK(ILibraryConflictEventSink);
   m_LoadModiferCookie = REGISTER_EVENT_SINK(ILoadModifiersEventSink);
   m_LossParametersCookie = REGISTER_EVENT_SINK(ILossParametersEventSink);
   m_ReportCookie = REGISTER_EVENT_SINK(IReporterEventSink);
}

void CPGSuperDocProxyAgent::UnadviseEventSinks()
{
    UNREGISTER_EVENT_SINK(IBridgeDescriptionEventSink, m_BridgeDescCookie);
    UNREGISTER_EVENT_SINK(IEnvironmentEventSink, m_EnvironmentCookie);
    UNREGISTER_EVENT_SINK(IProjectPropertiesEventSink, m_ProjectPropertiesCookie);
    UNREGISTER_EVENT_SINK(IEAFDisplayUnitsEventSink, m_DisplayUnitsCookie);
    UNREGISTER_EVENT_SINK(ISpecificationEventSink, m_SpecificationCookie);
    UNREGISTER_EVENT_SINK(IRatingSpecificationEventSink, m_RatingSpecificationCookie);
    UNREGISTER_EVENT_SINK(ILibraryConflictEventSink, m_LibraryConflictGuiCookie);
    UNREGISTER_EVENT_SINK(ILoadModifiersEventSink, m_LoadModiferCookie);
    UNREGISTER_EVENT_SINK(ILossParametersEventSink, m_LossParametersCookie);
    UNREGISTER_EVENT_SINK(IReporterEventSink, m_ReportCookie);
}

std::shared_ptr<IBridgeModelViewController> CPGSuperDocProxyAgent::CreateBridgeModelView()
{
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   CView* pView = pViewReg->CreateView(m_BridgeModelEditorViewKey);

   std::shared_ptr<IBridgeModelViewController> controller;
   if (pView && pView->IsKindOf(RUNTIME_CLASS(CBridgeViewPane)))
   {
      CBridgeViewPane* pPane = (CBridgeViewPane*)pView;
      CBridgeModelViewChildFrame* pFrame = pPane->GetFrame();
      CEAFViewControllerFactory* pFactory = dynamic_cast<CEAFViewControllerFactory*>(pFrame);
      if (pFactory)
      {
         controller = std::dynamic_pointer_cast<IBridgeModelViewController>(pFactory->GetViewController());
      }
   }
   return controller;
}

std::shared_ptr<IGirderModelViewController> CPGSuperDocProxyAgent::CreateGirderView(const CGirderKey& girderKey)
{
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   CView* pView = pViewReg->CreateView(m_GirderModelEditorViewKey,(void*)&girderKey);

   std::shared_ptr<IGirderModelViewController> controller;
   if (pView && pView->IsKindOf(RUNTIME_CLASS(CGirderModelElevationView)))
   {
      CGirderModelElevationView* pGirderElevationView = (CGirderModelElevationView*)pView;
      CGirderModelChildFrame* pFrame = pGirderElevationView->GetFrame();
      CEAFViewControllerFactory* pFactory = dynamic_cast<CEAFViewControllerFactory*>(pFrame);
      if (pFactory)
      {
         controller = std::dynamic_pointer_cast<IGirderModelViewController>(pFactory->GetViewController());
      }
   }
   return controller;
}

std::shared_ptr<ILoadsViewController> CPGSuperDocProxyAgent::CreateLoadsView()
{
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   CView* pView = pViewReg->CreateView(m_LoadsViewKey);

   std::shared_ptr<ILoadsViewController> controller;
   if (pView && pView->IsKindOf(RUNTIME_CLASS(CEditLoadsView)))
   {
      CEditLoadsView* pLoadsView = (CEditLoadsView*)pView;
      CEditLoadsChildFrame* pFrame = (CEditLoadsChildFrame*)pLoadsView->GetParentFrame();
      CEAFViewControllerFactory* pFactory = dynamic_cast<CEAFViewControllerFactory*>(pFrame);
      if (pFactory)
      {
         controller = std::dynamic_pointer_cast<ILoadsViewController>(pFactory->GetViewController());
      }
   }
   return controller;
}

void CPGSuperDocProxyAgent::CreateLibraryEditorView()
{
   GET_IFACE(IEAFViewRegistrar,pViewReg);
   pViewReg->CreateView(m_LibraryEditorViewKey);
}

void CPGSuperDocProxyAgent::CreateReportView(IndexType rptIdx,BOOL bPromptForSpec)
{
   CEAFReportViewCreationData data;
   data.m_RptIdx = rptIdx;
   data.m_bPromptForSpec = bPromptForSpec;

   GET_IFACE(IEAFReportManager,pRptMgr);
   data.m_pRptMgr = pRptMgr;

   GET_IFACE(IEAFViewRegistrar,pViewReg);
   pViewReg->CreateView(m_ReportViewKey,(LPVOID)&data);
}

void CPGSuperDocProxyAgent::BuildReportMenu(std::shared_ptr<WBFL::EAF::Menu> pMenu,bool bQuickReport)
{
   m_pMyDocument->BuildReportMenu(pMenu,bQuickReport);
}

std::shared_ptr<IEAFViewController> CPGSuperDocProxyAgent::CreateGraphView(IndexType graphIdx)
{
   CEAFGraphViewCreationData data;
   GET_IFACE(IEAFGraphManager,pGraphMgr);
   data.m_pIGraphMgr = pGraphMgr;
   data.m_GraphIndex = graphIdx;

   GET_IFACE(IEAFViewRegistrar,pViewReg);
   CView* pView = pViewReg->CreateView(m_GraphingViewKey,(LPVOID)&data);

   std::shared_ptr<IEAFViewController> controller;
   if (pView && pView->IsKindOf(RUNTIME_CLASS(CGraphView)))
   {
      CGraphView* pGraphView = (CGraphView*)pView;
      CEAFGraphChildFrame* pFrame = (CEAFGraphChildFrame*)pGraphView->GetFrame();

      CEAFViewControllerFactory* pFactory = dynamic_cast<CEAFViewControllerFactory*>(pFrame);
      ATLASSERT(pFactory != nullptr);
      if (pFactory)
      {
         controller = pFactory->GetViewController();
      }
   }
   return controller;
}

std::shared_ptr<IEAFViewController> CPGSuperDocProxyAgent::CreateGraphView(LPCTSTR lpszGraph)
{
   GET_IFACE(IEAFGraphManager, pGraphMgr);
   IndexType nGraphs = pGraphMgr->GetGraphBuilderCount();
   for (IndexType graphIdx = 0; graphIdx < nGraphs; graphIdx++)
   {
      auto& graphBuilder = pGraphMgr->GetGraphBuilder(graphIdx);
      if (CString(lpszGraph).Compare(graphBuilder.GetName().c_str()) == 0)
      {
         return CreateGraphView(graphIdx);
      }
   }

   ATLASSERT(false); // graph name not found
   return nullptr;
}

void CPGSuperDocProxyAgent::BuildGraphMenu(std::shared_ptr<WBFL::EAF::Menu> pMenu)
{
   m_pMyDocument->BuildGraphMenu(pMenu);
}

long CPGSuperDocProxyAgent::GetBridgeModelEditorViewKey()
{
   return m_BridgeModelEditorViewKey;
}

long CPGSuperDocProxyAgent::GetGirderModelEditorViewKey()
{
   return m_GirderModelEditorViewKey;
}

long CPGSuperDocProxyAgent::GetLibraryEditorViewKey()
{
   return m_LibraryEditorViewKey;
}

long CPGSuperDocProxyAgent::GetReportViewKey()
{
   return m_ReportViewKey;
}

long CPGSuperDocProxyAgent::GetGraphingViewKey()
{
   return m_GraphingViewKey;
}

long CPGSuperDocProxyAgent::GetLoadsViewKey()
{
   return m_LoadsViewKey;
}


///////////////////////////////////////////////////
void CPGSuperDocProxyAgent::OnStatusChanged()
{
   if ( m_pBroker )
   {
      GET_IFACE(IEAFToolbars,pToolBars);
      auto pToolBar = pToolBars->GetToolBar(GetStdToolBarID());

      if ( pToolBar == nullptr )
         return;
   
      GET_IFACE(IEAFStatusCenter,pStatusCenter);
      switch(pStatusCenter->GetSeverity())
      {
      case WBFL::EAF::StatusSeverityType::Information:
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER, nullptr, FALSE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER2,nullptr, TRUE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER3,nullptr, TRUE);
         break;

      case WBFL::EAF::StatusSeverityType::Warning:
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER, nullptr, TRUE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER2,nullptr, FALSE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER3,nullptr, TRUE);
         break;

      case WBFL::EAF::StatusSeverityType::Error:
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER, nullptr, TRUE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER2,nullptr, TRUE);
         pToolBar->HideButton(EAFID_VIEW_STATUSCENTER3,nullptr, FALSE);
         break;
      }
   }
}

void CPGSuperDocProxyAgent::OnUIHintsReset()
{
   Fire_OnUIHintsReset();
}

//////////////////////////////////////////////////////////
// Agent
bool CPGSuperDocProxyAgent::RegisterInterfaces()
{
   EAF_AGENT_REGISTER_INTERFACES;

   REGISTER_INTERFACE(IEditByUI);
   REGISTER_INTERFACE(IDesign);
   REGISTER_INTERFACE(IViews);
   REGISTER_INTERFACE(ISelection);
   REGISTER_INTERFACE(IUIEvents);
   REGISTER_INTERFACE(IUpdateTemplates);
   REGISTER_INTERFACE(IVersionInfo);
   REGISTER_INTERFACE(IRegisterViewEvents);
   REGISTER_INTERFACE(IExtendPGSuperUI);
   REGISTER_INTERFACE(IExtendPGSpliceUI);
   REGISTER_INTERFACE(IDocumentType);

   return true;
}

bool CPGSuperDocProxyAgent::Init()
{
   EAF_AGENT_INIT;
   AdviseEventSinks();
   return true;
}

bool CPGSuperDocProxyAgent::Reset()
{
   EAF_AGENT_RESET;

   m_pMyDocument->GetTransactionManager().Clear();
   return true;
}

bool CPGSuperDocProxyAgent::ShutDown()
{
   EAF_AGENT_SHUTDOWN;

   UnadviseEventSinks();


   return true;
}

CLSID CPGSuperDocProxyAgent::GetCLSID() const
{
   return CLSID_PGSuperDocProxyAgent;
}

////////////////////////////////////////////////////////////////////
// IAgentUIIntegration

void CPGSuperDocProxyAgent::IntegrateWithUI(bool bIntegrate)
{
   if ( bIntegrate )
   {
      RegisterViews();
      CreateToolBars();
      CreateAcceleratorKeys();
      CreateStatusBar();
      AddInputWindows();
   }
   else
   {
      ResetStatusBar();
      RemoveAcceleratorKeys();
      RemoveToolBars();
      UnregisterViews();
   }
}

void CPGSuperDocProxyAgent::AddInputWindows()
{
   GET_IFACE(IEAFInputWindows,pWindows);
   VERIFY(pWindows->AddInputWindow(PGS::DistributionFactorsPart, [this](const auto&) { m_pMyDocument->OnLoadsLldf(); }));

   using Location = WBFL::EAF::InputLocation;
   const auto add = [&](LPCTSTR part, std::function<void(const Location&)> open) { VERIFY(pWindows->AddInputWindow(part, std::move(open))); };
   add(PGS::InputPart::Bridge, [this](const Location& at) { EditBridgeDescription(at.Page.c_str()); });
   add(PGS::InputPart::Alignment, [this](const Location& at) { EditAlignmentDescription(at.Page.c_str()); });
   add(PGS::InputPart::Girder, [this](const Location& at)
   {
      const auto key = PGS::GetSegmentKey(at);
      if (key.segmentIndex == INVALID_INDEX) EditGirderDescription(key, at.Page.c_str());
      else EditSegmentDescription(key, at.Page.c_str());
   });
   add(PGS::InputPart::ClosureJoint, [this](const Location& at) { EditClosureJointDescription(PGS::GetSegmentKey(at), at.Page.c_str()); });
   add(PGS::InputPart::Pier, [this](const Location& at) { EditPierDescription(PGS::GetLocationID(at, _T("pier")), at.Page.c_str()); });
   add(PGS::InputPart::Bearings, [this](const Location&) { EditBearings(); });
   add(PGS::InputPart::DeckCasting, [this](const Location&) { EditCastDeckActivity(); });
   add(PGS::InputPart::LiveLoads, [this](const Location&) { EditLiveLoads(); });
   add(PGS::InputPart::Library, [this](const Location&) { CreateLibraryEditorView(); });
   add(PGS::InputPart::ProjectCriteria, [this](const Location& at)
   {
      GET_IFACE(ISpecification, pSpec);
      GET_IFACE(ILibrary, pLib);
      const auto* pEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
      if (pEntry && pEntry->IsEditingEnabled()) pLib->GetSpecLibrary()->EditEntry(pEntry->GetName().c_str(), at.Page == _T("Losses") ? SPEC_PAGE_LOSSES : SPEC_PAGE_DESCRIPTION);
      else SelectProjectCriteria(); // an entry of the master library can't be changed, but another one can be selected
   });
   add(PGS::InputPart::Timeline, [this](const Location&) { EditTimeline(); });
   add(PGS::InputPart::EffectiveFlangeWidth, [this](const Location&) { EditEffectiveFlangeWidth(); });

   // by ID: the position of a load changes when another load is deleted
   add(PGS::InputPart::PointLoad, [this](const Location& at) { EditPointLoadByID((LoadIDType)PGS::GetLocationID(at, _T("load"))); });
   add(PGS::InputPart::DistributedLoad, [this](const Location& at) { EditDistributedLoadByID((LoadIDType)PGS::GetLocationID(at, _T("load"))); });
   add(PGS::InputPart::MomentLoad, [this](const Location& at) { EditMomentLoadByID((LoadIDType)PGS::GetLocationID(at, _T("load"))); });

   // The user sees the calculated factors, and can change them, before the project has them
   VERIFY(pWindows->AddResolutionWindow(PGS::RangeOfApplicabilityRule, PGS::DirectInputResolution, [this](auto) { m_pMyDocument->EnterLldf(); }));
}

////////////////////////////////////////////////////////////////////
// IBridgeDescriptionEventSink
HRESULT CPGSuperDocProxyAgent::OnBridgeChanged(CBridgeChangedHint* pHint)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   //
   // Check to see if the bridge has changed in such a way that the
   // selected element is no longer valid
   //
   GET_IFACE(IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();

   SpanIndexType nSpans = pBridgeDesc->GetSpanCount();

   CSelection selection = m_pMyDocument->GetSelection();

   bool bClearSelection = false;

   if ( selection.Type == CSelection::Span )
   {
      const CSpanData2* pSpan = pBridgeDesc->GetSpan(selection.SpanIdx);
      if ( pSpan == nullptr )
      {
         // the selected span no longer exists
         bClearSelection = true;
      }
   }
   else if ( selection.Type == CSelection::Girder || selection.Type == CSelection::Segment )
   {
      if ( selection.GroupIdx == INVALID_INDEX )
      {
         bClearSelection = true;
      }
      else
      {
         const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(selection.GroupIdx);
         if ( pGroup == nullptr || pGroup->GetGirderCount() <= selection.GirderIdx )
         {
            // the selected girder no longer exists
            bClearSelection = true;
         }
      }
   }
   else if ( selection.Type == CSelection::Pier )
   {
      PierIndexType pierIdx = selection.PierIdx;
      const CPierData2* pPier = pBridgeDesc->GetPier(pierIdx);
      if ( pPier == nullptr )
         bClearSelection = true;
   }
   else if (selection.Type == CSelection::TemporarySupport)
   {
      // not with FindTemporarySupport, which is for a support that must be there. This one can just have been deleted
      bClearSelection = true;
      for (SupportIndexType tsIdx = 0; tsIdx < pBridgeDesc->GetTemporarySupportCount(); tsIdx++)
      {
         if (pBridgeDesc->GetTemporarySupport(tsIdx)->GetID() == selection.tsID)
         {
            bClearSelection = false;
            break;
         }
      }
   }

   if ( bClearSelection )
      m_pMyDocument->ClearSelection();

   m_pMyDocument->SetModifiedFlag();

   std::shared_ptr<CBridgeHint> pBridgeHint;
   if ( pHint )
   {
      pBridgeHint = std::make_shared<CBridgeHint>();
      pBridgeHint->PierIdx = pHint->PierIdx;
      pBridgeHint->PierFace = pHint->PierFace;
      pBridgeHint->bAdded = pHint->bAdded;
   }

   std::shared_ptr<CObject> pObjHint = std::dynamic_pointer_cast<CObject,CBridgeHint>(pBridgeHint);
   FireEvent( 0, HINT_BRIDGECHANGED, pObjHint );

   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnGirderFamilyChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   GET_IFACE(IEAFDocument,pDoc);
   pDoc->SetModified();
   FireEvent( 0, HINT_GIRDERFAMILYCHANGED, nullptr );
   return S_OK;
}
   
HRESULT CPGSuperDocProxyAgent::OnGirderChanged(const CGirderKey& girderKey,Uint32 lHint)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   std::shared_ptr<CGirderHint> pHint(std::make_shared<CGirderHint>());
   pHint->lHint   = lHint;
   pHint->girderKey = girderKey;

   FireEvent(nullptr,HINT_GIRDERCHANGED,pHint);

   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnLiveLoadChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_LIVELOADCHANGED, nullptr );
   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnLiveLoadNameChanged(LPCTSTR strOldName,LPCTSTR strNewName)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();
   
   FireEvent( 0, HINT_LIVELOADCHANGED, nullptr );
   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnConstructionLoadChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_BRIDGECHANGED, nullptr );
   return S_OK;
}

// IEnvironmentEventSink
HRESULT CPGSuperDocProxyAgent::OnExposureConditionChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_ENVCHANGED, nullptr );
   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnClimateConditionChanged()
{
    AFX_MANAGE_STATE(AfxGetAppModuleState());
    m_pMyDocument->SetModifiedFlag();

    FireEvent(0, HINT_ENVCHANGED, nullptr);
    return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnRelHumidityChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_ENVCHANGED, nullptr );
   return S_OK;
}

// IProjectPropertiesEventSink
HRESULT CPGSuperDocProxyAgent::OnProjectPropertiesChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_PROJECTPROPERTIESCHANGED, nullptr );
   return S_OK;
}

// IEAFDisplayUnitsEventSink
HRESULT CPGSuperDocProxyAgent::OnUnitsChanging()
{
   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnUnitsChanged(WBFL::EAF::UnitMode newUnitMode)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   GET_IFACE(IEAFDisplayUnits,pDisplayUnits);

   CComPtr<IDocUnitSystem> pDocUnitSystem;
   m_pMyDocument->GetDocUnitSystem(&pDocUnitSystem);
   pDocUnitSystem->put_UnitMode(UnitModeType(pDisplayUnits->GetUnitMode()));

   FireEvent( 0, HINT_UNITSCHANGED, nullptr );
   return S_OK;
}

// ISpecificationEventSink
HRESULT CPGSuperDocProxyAgent::OnSpecificationChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();
   m_pMyDocument->UpdateProjectCriteriaIndicator();
   m_pMyDocument->UpdateAnalysisTypeStatusIndicator();

   FireEvent( 0, HINT_SPECCHANGED, nullptr );
   return S_OK;
}

// ISpecificationEventSink
HRESULT CPGSuperDocProxyAgent::OnReportsChanged()
{
    m_pMyDocument->PopulateReportMenu();

    return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnAnalysisTypeChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();
   m_pMyDocument->UpdateAnalysisTypeStatusIndicator();

   FireEvent( 0, HINT_ANALYSISTYPECHANGED, nullptr );
   return S_OK;
}

// IRatingSpecificationEventSink
HRESULT CPGSuperDocProxyAgent::OnRatingSpecificationChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_RATINGSPECCHANGED, nullptr );
   return S_OK;
}

// ILoadModifierEventSink
HRESULT CPGSuperDocProxyAgent::OnLoadModifiersChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();

   FireEvent( 0, HINT_LOADMODIFIERSCHANGED, nullptr );
   return S_OK;
}

// ILossParametersEventSink
HRESULT CPGSuperDocProxyAgent::OnLossParametersChanged()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();
   
   FireEvent( 0, HINT_LOSSPARAMETERSCHANGED, nullptr );
   return S_OK;
}

HRESULT CPGSuperDocProxyAgent::OnLibraryConflictResolved()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SetModifiedFlag();
   return S_OK;
}

/////////////////////////////////////////////////////////////////////////
// ISelection
CSelection CPGSuperDocProxyAgent::GetSelection()
{
   return m_pMyDocument->GetSelection();
}

void CPGSuperDocProxyAgent::ClearSelection()
{
   m_pMyDocument->ClearSelection();
}

PierIndexType CPGSuperDocProxyAgent::GetSelectedPier()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return selection.PierIdx;
}

SpanIndexType CPGSuperDocProxyAgent::GetSelectedSpan()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return selection.SpanIdx;
}

CGirderKey CPGSuperDocProxyAgent::GetSelectedGirder()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return CGirderKey(selection.GroupIdx,selection.GirderIdx);
}

CSegmentKey CPGSuperDocProxyAgent::GetSelectedSegment()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return CSegmentKey(selection.GroupIdx,selection.GirderIdx,selection.SegmentIdx);
}

CClosureKey CPGSuperDocProxyAgent::GetSelectedClosureJoint()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return CClosureKey(selection.GroupIdx,selection.GirderIdx,selection.SegmentIdx);
}

SupportIDType CPGSuperDocProxyAgent::GetSelectedTemporarySupport()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return selection.tsID;
}

bool CPGSuperDocProxyAgent::IsDeckSelected()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return selection.Type == CSelection::Deck;
}

bool CPGSuperDocProxyAgent::IsAlignmentSelected()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   return selection.Type == CSelection::Alignment;
}

bool CPGSuperDocProxyAgent::IsRailingSystemSelected(pgsTypes::TrafficBarrierOrientation orientation)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   CSelection selection = m_pMyDocument->GetSelection();
   if (orientation == pgsTypes::tboLeft)
   {
      return selection.Type == CSelection::LeftRailingSystem;
   }
   else
   {
      return selection.Type == CSelection::RightRailingSystem;
   }
}

void CPGSuperDocProxyAgent::SelectPier(PierIndexType pierIdx)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectPier(pierIdx);
}

void CPGSuperDocProxyAgent::SelectSpan(SpanIndexType spanIdx)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectSpan(spanIdx);
}

void CPGSuperDocProxyAgent::SelectGirder(const CGirderKey& girderKey)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectGirder(girderKey);
}

void CPGSuperDocProxyAgent::SelectSegment(const CSegmentKey& segmentKey)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectSegment(segmentKey);
}

void CPGSuperDocProxyAgent::SelectClosureJoint(const CClosureKey& closureKey)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectClosureJoint(closureKey);
}

void CPGSuperDocProxyAgent::SelectTemporarySupport(SupportIDType tsID)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   m_pMyDocument->SelectTemporarySupport(tsID);
}

void CPGSuperDocProxyAgent::SelectDeck()
{
   m_pMyDocument->SelectDeck();
}

void CPGSuperDocProxyAgent::SelectAlignment()
{
   m_pMyDocument->SelectAlignment();
}

void CPGSuperDocProxyAgent::SelectRailingSystem(pgsTypes::TrafficBarrierOrientation orientation)
{
   m_pMyDocument->SelectTrafficBarrier(orientation);
}

Float64 CPGSuperDocProxyAgent::GetSectionCutStation()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());

   POSITION pos = m_pMyDocument->GetFirstViewPosition();
   CView* pView;
   while ( pos != nullptr )
   {
      pView = m_pMyDocument->GetNextView(pos);
      if ( pView->IsKindOf( RUNTIME_CLASS(CBridgePlanView) ) )
      {
         CBridgePlanView* pPlanView = (CBridgePlanView*)pView;
         CFrameWnd* pParentFrame = pPlanView->GetParentFrame();
         ASSERT_KINDOF(CBridgeModelViewChildFrame,pParentFrame);
         CBridgeModelViewChildFrame* pFrame = (CBridgeModelViewChildFrame*)pParentFrame;
         return pFrame->GetCurrentCutLocation();
      }
   };

   ASSERT(false); // should never get here
   return -99999;
}


/////////////////////////////////////////////////////////////////////////
// IUpdateTemplates
bool CPGSuperDocProxyAgent::UpdatingTemplates()
{
   CEAFDocTemplate* pTemplate = (CEAFDocTemplate*)(m_pMyDocument->GetDocTemplate());
   auto pluginApp = pTemplate->GetPluginApp();
   auto pPGSuperPlugin = std::dynamic_pointer_cast<CPGSuperPluginApp>(pluginApp);
   if ( pPGSuperPlugin )
      return pPGSuperPlugin->UpdatingTemplates();

   auto pPGSplicePlugin = std::dynamic_pointer_cast<CPGSplicePluginApp>(pluginApp);
   if ( pPGSplicePlugin )
      return pPGSplicePlugin->UpdatingTemplates();

   return false;
}

/////////////////////////////////////////////////////////////////////////
// IUIEvents
void CPGSuperDocProxyAgent::HoldEvents(bool bHold)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   if ( bHold )
   {
      m_EventHoldCount++;
   }
   else
   {
      m_EventHoldCount--;
   }

   if ( m_EventHoldCount <= 0 )
   {
      m_EventHoldCount = 0;
      m_UIEvents.clear();
   }
}

// Translates the events of the agents to updates of the views. What to do when a view fails isn't decided here: the document does that
// (CEAFDocument::UpdateAllViews).
void CPGSuperDocProxyAgent::FirePendingEvents()
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   if ( m_EventHoldCount == 0 )
   {
      return;
   }

   if ( 1 == m_EventHoldCount )
   {
      m_EventHoldCount--;

      // Events can be held and canceled again while the views are updated (IProjectEdit::DiscardResults), so the list that is being
      // read is a separate one
      std::vector<UIEvent> events;
      events.swap(m_UIEvents);
      for (const auto& event : events)
      {
         m_pMyDocument->UpdateAllViews(event.pSender, event.lHint, event.pHint.get());
      }
   }
   else
   {
      m_EventHoldCount--;
   }
}

void CPGSuperDocProxyAgent::CancelPendingEvents()
{
   m_EventHoldCount--;
   if ( m_EventHoldCount <= 0 )
   {
      m_EventHoldCount = 0;
      m_UIEvents.clear();
   }
}

void CPGSuperDocProxyAgent::FireEvent(CView* pSender,LPARAM lHint,std::shared_ptr<CObject> pHint)
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
   if ( 0 < m_EventHoldCount )
   {
      UIEvent event;
      event.pSender = pSender;
      event.lHint = lHint;
      event.pHint = pHint;

      // skip all but one result hint - firing multiple result hints 
      // causes the UI to unnecessarily update multiple times
      bool skip = false;
      if ( MIN_RESULTS_HINT <= lHint && lHint <= MAX_RESULTS_HINT )
      {
         // the current hint is in the range that indicates analysis results are going to be updated
         std::vector<UIEvent>::iterator iter(m_UIEvents.begin());
         std::vector<UIEvent>::iterator iterEnd(m_UIEvents.end());
         for ( ; iter != iterEnd; iter++ )
         {
            UIEvent e = *iter;
            if ( MIN_RESULTS_HINT <= e.lHint && e.lHint <= MAX_RESULTS_HINT )
            {
               // we already have a hint in that range
               skip = true;
               break;
            }
         }
      }

      if (!skip)
      {
         m_UIEvents.push_back(event);
      }
   }
   else
   {
      m_pMyDocument->UpdateAllViews(pSender,lHint,pHint.get());
   }
}

///////////////////////////////////////////////////////////////////////////////////
// IEditByUI
void CPGSuperDocProxyAgent::EditBridgeDescription(LPCTSTR pageName)
{
   m_pMyDocument->EditBridgeDescription(pageName);
}

void CPGSuperDocProxyAgent::EditAlignmentDescription(LPCTSTR pageName)
{
   m_pMyDocument->EditAlignmentDescription(pageName);
}

bool CPGSuperDocProxyAgent::EditSegmentDescription(const CSegmentKey& segmentKey, LPCTSTR pageName)
{
   return m_pMyDocument->EditGirderSegmentDescription(segmentKey,pageName);
}

bool CPGSuperDocProxyAgent::EditSegmentDescription()
{
   return m_pMyDocument->EditGirderSegmentDescription();
}

bool CPGSuperDocProxyAgent::EditClosureJointDescription(const CClosureKey& closureKey, LPCTSTR pageName)
{
   return m_pMyDocument->EditClosureJointDescription(closureKey,pageName);
}

bool CPGSuperDocProxyAgent::EditGirderDescription(const CGirderKey& girderKey, LPCTSTR pageName)
{
   return m_pMyDocument->EditGirderDescription(girderKey,pageName);
}

bool CPGSuperDocProxyAgent::EditGirderDescription()
{
   return m_pMyDocument->EditGirderDescription();
}

bool CPGSuperDocProxyAgent::EditSpanDescription(SpanIndexType spanIdx, LPCTSTR pageName)
{
   return m_pMyDocument->EditSpanDescription(spanIdx,pageName);
}

bool CPGSuperDocProxyAgent::EditPierDescription(PierIndexType pierIdx, LPCTSTR pageName)
{
   return m_pMyDocument->EditPierDescription(pierIdx,pageName);
}

bool CPGSuperDocProxyAgent::EditTemporarySupportDescription(PierIndexType pierIdx, LPCTSTR pageName)
{
   if (IsPGSpliceDocument())
   {
      CPGSpliceDoc* pPGSplice = dynamic_cast<CPGSpliceDoc*>(m_pMyDocument);
      ATLASSERT(pPGSplice != nullptr);

      GET_IFACE(IBridgeDescription,pIBridgeDesc);
      const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      const CTemporarySupportData* pTsData = pBridgeDesc->GetTemporarySupport(pierIdx);

      PierIndexType tsid = pTsData->GetID();

      return pPGSplice->EditTemporarySupportDescription(tsid, pageName);
   }
   else
   {
      return false;
   }
}

void CPGSuperDocProxyAgent::EditLiveLoads()
{
   return m_pMyDocument->OnLiveLoads();
}

void CPGSuperDocProxyAgent::EditLiveLoadDistributionFactors(pgsTypes::DistributionFactorMethod method,WBFL::LRFD::RangeOfApplicabilityAction roaAction)
{
   return m_pMyDocument->OnLoadsLldf(method,roaAction);
}

bool CPGSuperDocProxyAgent::EditPointLoad(IndexType loadIdx)
{
   return m_pMyDocument->EditPointLoad(loadIdx);
}

bool CPGSuperDocProxyAgent::EditPointLoadByID(LoadIDType loadID)
{
   return m_pMyDocument->EditPointLoadByID(loadID);
}

bool CPGSuperDocProxyAgent::EditDistributedLoad(IndexType loadIdx)
{
   return m_pMyDocument->EditDistributedLoad(loadIdx);
}

bool CPGSuperDocProxyAgent::EditDistributedLoadByID(LoadIDType loadID)
{
   return m_pMyDocument->EditDistributedLoadByID(loadID);
}

bool CPGSuperDocProxyAgent::EditMomentLoad(IndexType loadIdx)
{
   return m_pMyDocument->EditMomentLoad(loadIdx);
}

bool CPGSuperDocProxyAgent::EditMomentLoadByID(LoadIDType loadID)
{
   return m_pMyDocument->EditMomentLoadByID(loadID);
}

bool CPGSuperDocProxyAgent::EditTimeline()
{
   return m_pMyDocument->EditTimeline();
}

bool CPGSuperDocProxyAgent::EditCastDeckActivity()
{
   return m_pMyDocument->EditCastDeckActivity();
}

UINT CPGSuperDocProxyAgent::GetStdToolBarID()
{
   return m_StdToolBarID;
}

UINT CPGSuperDocProxyAgent::GetLibToolBarID()
{
   return m_LibToolBarID;
}

UINT CPGSuperDocProxyAgent::GetHelpToolBarID()
{
   return m_HelpToolBarID;
}

bool CPGSuperDocProxyAgent::EditDirectSelectionPrestressing(const CSegmentKey& segmentKey)
{
   return m_pMyDocument->EditDirectSelectionPrestressing(segmentKey);
}

bool CPGSuperDocProxyAgent::EditDirectRowInputPrestressing(const CSegmentKey& segmentKey)
{
   return m_pMyDocument->EditDirectRowInputPrestressing(segmentKey);
}

bool CPGSuperDocProxyAgent::EditDirectStrandInputPrestressing(const CSegmentKey& segmentKey)
{
   return m_pMyDocument->EditDirectStrandInputPrestressing(segmentKey);
}

void CPGSuperDocProxyAgent::AddPointLoad(const CPointLoadData& loadData)
{
   m_pMyDocument->AddPointLoad(loadData);
}

void CPGSuperDocProxyAgent::DeletePointLoad(IndexType loadIdx)
{
   m_pMyDocument->DeletePointLoad(loadIdx);
}

void CPGSuperDocProxyAgent::AddDistributedLoad(const CDistributedLoadData& loadData)
{
   m_pMyDocument->AddDistributedLoad(loadData);
}

void CPGSuperDocProxyAgent::DeleteDistributedLoad(IndexType loadIdx)
{
   m_pMyDocument->DeleteDistributedLoad(loadIdx);
}

void CPGSuperDocProxyAgent::AddMomentLoad(const CMomentLoadData& loadData)
{
   m_pMyDocument->AddMomentLoad(loadData);
}

void CPGSuperDocProxyAgent::DeleteMomentLoad(IndexType loadIdx)
{
   m_pMyDocument->DeleteMomentLoad(loadIdx);
}

bool CPGSuperDocProxyAgent::EditEffectiveFlangeWidth()
{
   return m_pMyDocument->EditEffectiveFlangeWidth();
}

bool CPGSuperDocProxyAgent::SelectProjectCriteria()
{
   return m_pMyDocument->SelectProjectCriteria();
}

bool CPGSuperDocProxyAgent::EditBearings()
{
   return m_pMyDocument->DoEditBearing();
}

bool CPGSuperDocProxyAgent::EditHaunch()
{
   return m_pMyDocument->DoEditHaunch();
}

///////////////////////////////////////////////////////////////////////////////////
// IDesign
void CPGSuperDocProxyAgent::DesignGirder(bool bPrompt,bool bDesignSlabOffset,const CGirderKey& girderKey)
{
   arSlabOffsetDesignType designSlabOffset = bDesignSlabOffset ? sodDesignHaunch : sodPreserveHaunch;

   ((CPGSuperDoc*)m_pMyDocument)->DesignGirder(bPrompt,designSlabOffset,girderKey);
}

bool CPGSuperDocProxyAgent::DesignHaunch(const CGirderKey& girderKey)
{
   return ((CPGSuperDoc*)m_pMyDocument)->DesignHaunch(girderKey);
}

///////////////////////////////////////////////////////////////////////////////////
// IVersionInfo
CString CPGSuperDocProxyAgent::GetVersionString(bool bIncludeBuildNumber)
{
   CString str(_T("Version "));
   str += GetVersion(bIncludeBuildNumber);
#if defined _BETA_VERSION
   str += CString(_T(" BETA"));
#endif

   str += CString(_T(" - Built on "));
   str += CString(__DATE__);
   return str;
}

CString CPGSuperDocProxyAgent::GetVersion(bool bIncludeBuildNumber)
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   CWinApp* pApp = AfxGetApp();
   CString strExe( pApp->m_pszExeName );
   strExe += _T(".dll");

   CVersionInfo verInfo;
   verInfo.Load(strExe);
   

#if defined _DEBUG || defined _BETA_VERSION
   // always include the build number in debug and beta versions
   bIncludeBuildNumber = true;
#endif
   CString strVersion = verInfo.GetProductVersionAsString(bIncludeBuildNumber);

   return strVersion;
}

// IRegisterViewEvents
IDType CPGSuperDocProxyAgent::RegisterBridgePlanViewCallback(IBridgePlanViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterBridgePlanViewCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterBridgeSectionViewCallback(IBridgeSectionViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterBridgeSectionViewCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterAlignmentPlanViewCallback(IAlignmentPlanViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterAlignmentPlanViewCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterAlignmentProfileViewCallback(IAlignmentProfileViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterAlignmentProfileViewCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterGirderElevationViewCallback(IGirderElevationViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterGirderElevationViewCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterGirderSectionViewCallback(IGirderSectionViewEventCallback* pCallback)
{
   return m_pMyDocument->RegisterGirderSectionViewCallback(pCallback);
}

void CPGSuperDocProxyAgent::UnregisterBridgePlanViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterBridgePlanViewCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterBridgeSectionViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterBridgeSectionViewCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterAlignmentPlanViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterAlignmentPlanViewCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterAlignmentProfileViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterAlignmentProfileViewCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterGirderElevationViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterGirderElevationViewCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterGirderSectionViewCallback(IDType ID)
{
   m_pMyDocument->UnregisterGirderSectionViewCallback(ID);
}

IDType CPGSuperDocProxyAgent::RegisterEditPierCallback(IEditPierCallback* pCallback,ICopyPierPropertiesCallback* pCopyCallback)
{
   return m_pMyDocument->RegisterEditPierCallback(pCallback, pCopyCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditTemporarySupportCallback(IEditTemporarySupportCallback* pCallback, ICopyTemporarySupportPropertiesCallback* pCopyCallBack)
{
   return m_pMyDocument->RegisterEditTemporarySupportCallback(pCallback, pCopyCallBack);
}

IDType CPGSuperDocProxyAgent::RegisterEditSpanCallback(IEditSpanCallback* pCallback)
{
   return m_pMyDocument->RegisterEditSpanCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditGirderCallback(IEditGirderCallback* pCallback,ICopyGirderPropertiesCallback* pCopyCallback)
{
   return m_pMyDocument->RegisterEditGirderCallback(pCallback,pCopyCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditSplicedGirderCallback(IEditSplicedGirderCallback* pCallback,ICopyGirderPropertiesCallback* pCopyCallback)
{
   return m_pMyDocument->RegisterEditSplicedGirderCallback(pCallback,pCopyCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditSegmentCallback(IEditSegmentCallback* pCallback)
{
   return m_pMyDocument->RegisterEditSegmentCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditClosureJointCallback(IEditClosureJointCallback* pCallback)
{
   return m_pMyDocument->RegisterEditClosureJointCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditBridgeCallback(IEditBridgeCallback* pCallback)
{
   return m_pMyDocument->RegisterEditBridgeCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditLoadRatingOptionsCallback(IEditLoadRatingOptionsCallback* pCallback)
{
   return m_pMyDocument->RegisterEditLoadRatingOptionsCallback(pCallback);
}

IDType CPGSuperDocProxyAgent::RegisterEditAlignmentCallback(IEditAlignmentCallback* pCallback)
{
   return m_pMyDocument->RegisterEditAlignmentCallback(pCallback);
}

void CPGSuperDocProxyAgent::UnregisterEditPierCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditPierCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditTemporarySupportCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditTemporarySupportCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditSpanCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditSpanCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditGirderCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditGirderCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditSplicedGirderCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditSplicedGirderCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditSegmentCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditSegmentCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditClosureJointCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditClosureJointCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditBridgeCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditBridgeCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditLoadRatingOptionsCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditLoadRatingOptionsCallback(ID);
}

void CPGSuperDocProxyAgent::UnregisterEditAlignmentCallback(IDType ID)
{
   m_pMyDocument->UnregisterEditAlignmentCallback(ID);
}

bool CPGSuperDocProxyAgent::IsPGSuperDocument() const
{
   return m_pMyDocument->IsKindOf(RUNTIME_CLASS(CPGSuperDoc)) ? true : false;
}

bool CPGSuperDocProxyAgent::IsPGSpliceDocument() const
{
   return m_pMyDocument->IsKindOf(RUNTIME_CLASS(CPGSpliceDoc)) ? true : false;
}


CBridgeModelViewChildFrame* CPGSuperDocProxyAgent::GetBridgeModelViewFrame()
{
   GET_IFACE(IEAFViewRegistrar, pViewReg);
   std::vector<CView*> vViews = pViewReg->GetRegisteredView(m_BridgeModelEditorViewKey);
   if (vViews.size() == 0)
   {
      vViews.push_back(pViewReg->CreateView(m_BridgeModelEditorViewKey));
   }

   CView* pView = vViews.front();
   CFrameWnd* pParentFrame = pView->GetParentFrame();
   ASSERT_KINDOF(CBridgeModelViewChildFrame, pParentFrame);
   CBridgeModelViewChildFrame* pFrame = (CBridgeModelViewChildFrame*)pParentFrame;
   return pFrame;
}

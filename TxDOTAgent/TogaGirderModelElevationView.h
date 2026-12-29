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

#if !defined(AFX_TogaGirderModelElevationView_H__E2B376CA_2D38_11D2_8EB4_006097DF3C68__INCLUDED_)
#define AFX_TogaGirderModelElevationView_H__E2B376CA_2D38_11D2_8EB4_006097DF3C68__INCLUDED_

#if _MSC_VER >= 1000
#pragma once

#include <EAF\EAFViewGuard.h>
#endif // _MSC_VER >= 1000
// TogaGirderModelElevationView.h : header file
//
class CTxDOTOptionalDesignDoc;

#include <DManip/DManip.h>
#include "TxDOTOptionalDesignGirderViewPage.h"

/////////////////////////////////////////////////////////////////////////////
// CTogaGirderModelElevationView view

class CTogaGirderModelElevationView : public CDisplayView, public WBFL::EAF::UI::IInputView
{
protected:
	CTogaGirderModelElevationView();           // protected constructor used by dynamic creation
	DECLARE_DYNCREATE(CTogaGirderModelElevationView)

protected:
   // This view draws the input. When it can't, it shows the message itself (EAF\EAFViewGuard.h)
   bool OnWindowProcException(UINT message, const std::exception_ptr& ex) override { return WBFL::EAF::UI::HandleViewException(this, message, ex); }

// Attributes
public:

   virtual DROPEFFECT CanDrop(COleDataObject* pDataObject,DWORD dwKeyState, const WBFL::Geometry::Point2d& point) override;


// Operations
public:
   void DoPrint(CDC* pDC, CPrintInfo* pInfo);

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTogaGirderModelElevationView)
	public:
	virtual void OnInitialUpdate() override;
	virtual void OnUpdate(CView* pSender, LPARAM lHint, CObject* pHint) override;
	virtual void OnDraw(CDC* pDC) override;
	//}}AFX_VIRTUAL

// Implementation
public:

protected:
	virtual ~CTogaGirderModelElevationView();
#ifdef _DEBUG
	virtual void AssertValid() const override;
	virtual void Dump(CDumpContext& dc) const override;
#endif

	// Generated message map functions
protected:
	//{{AFX_MSG(CTogaGirderModelElevationView)
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	//afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
	//afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnLeftEnd();
	afx_msg void OnLeftHp();
	afx_msg void OnCenter();
	afx_msg void OnRightHp();
	afx_msg void OnRightEnd();
	afx_msg void OnUserCut();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnViewSettings();
	afx_msg void OnDestroy();
   afx_msg BOOL OnMouseWheel(UINT nFlags,short zDelta,CPoint pt);
	//}}AFX_MSG

	DECLARE_MESSAGE_MAP()

private:
   CTxDOTOptionalDesignGirderViewPage* m_pFrame;
   bool                    m_First;
   long                    m_CurrID;

	std::shared_ptr<WBFL::DManip::iLegendDisplayObject> m_Legend;

   bool m_DoBlockUpdate;

   void BuildGirderDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildSupportDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildStrandDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey);
   void BuildStrandCGDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildRebarDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildDimensionDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildSectionCutDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
   void BuildStirrupDisplayObjects(CTxDOTOptionalDesignDoc* pDoc, std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey);
   
	std::shared_ptr<WBFL::DManip::DimensionLine> BuildDimensionLine(std::shared_ptr<WBFL::DManip::iDisplayList> pDL, const WBFL::Geometry::Point2d& fromPoint, const WBFL::Geometry::Point2d& toPoint, Float64 dimension);
	void BuildLine(std::shared_ptr<WBFL::DManip::iDisplayList> pDL, Float64 offset, WBFL::Geometry::Point2d fromPoint, WBFL::Geometry::Point2d toPoint, COLORREF color);
	void BuildDebondTick(std::shared_ptr<WBFL::DManip::iDisplayList> pDL, Float64 offset, WBFL::Geometry::Point2d tickPoint, COLORREF color);
	void UpdateDisplayObjects();

   bool m_bUpdateError;
   std::_tstring m_ErrorMsg;
};

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Developer Studio will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_TogaGirderModelElevationView_H__E2B376CA_2D38_11D2_8EB4_006097DF3C68__INCLUDED_)

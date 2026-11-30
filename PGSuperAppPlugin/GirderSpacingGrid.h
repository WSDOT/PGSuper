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

#if !defined(AFX_GIRDERSPACINGGRID_H_INCLUDED_)
#define AFX_GIRDERSPACINGGRID_H_INCLUDED_

#if _MSC_VER >= 1000
#pragma once
#endif // _MSC_VER >= 1000
// GirderSpacingGrid.h : header file
//

#include <PsgLib\GirderSpacing2.h>
#include <PsgLib\SpanData2.h>
#include <PsgLib\GirderGroupData.h>

class CGirderSpacingGrid;

void DDV_SpacingGrid(CDataExchange* pDX,int nIDC,CGirderSpacingGrid* pGrid);

/////////////////////////////////////////////////////////////////////////////
// CGirderSpacingGrid window

class CGirderSpacingGrid : public CGXGridWnd
{
	GRID_DECLARE_REGISTER()
// Construction
public:
	CGirderSpacingGrid();

// Attributes
public:

// Operations
public:
   void Enable(BOOL bEnable);

   void SetPierSkewAngle(Float64 skewAngle);

   bool InputSpacing() const;

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CGirderSpacingGrid)
	//}}AFX_VIRTUAL

// Implementation
public:
	virtual ~CGirderSpacingGrid();

	// Generated message map functions
protected:
	//{{AFX_MSG(CGirderSpacingGrid)
		// NOTE - the ClassWizard will add and remove member functions here.
   afx_msg void OnExpand();
   afx_msg void OnJoin();
	//}}AFX_MSG
   afx_msg void OnKillFocus(CWnd* pNewWnd);
   afx_msg LRESULT OnShowInvalidSpacing(WPARAM wParam,LPARAM lParam);
   afx_msg LRESULT OnSelectInvalidSpacing(WPARAM wParam,LPARAM lParam);
	DECLARE_MESSAGE_MAP()

public:
   // custom stuff for grid
   void CustomInit();
   void InitializeGridData(CGirderSpacing2* pGirderSpacing,CGirderGroupData* pGirderGroup,pgsTypes::PierFaceType pierFace,PierIndexType pierIdx,Float64 skewAngle,bool bAbutment,pgsTypes::SupportedDeckType deckType);
   void UpdateGrid();

   BOOL ValidateGirderSpacing();

   void DiscardEdit(); // discards the edit in progress, without validating it

private:
   BOOL m_bEnabled;
   PierIndexType m_PierIdx;
   bool m_bAbutment;
   Float64 m_PierSkewAngle;
   pgsTypes::SupportedDeckType m_DeckType;
   
   pgsTypes::PierFaceType m_PierFace;
   CGirderGroupData* m_pGirderGroup;
   CGirderSpacing2* m_pGirderSpacing;

   std::vector<Float64> m_MinGirderSpacing;
   std::vector<Float64> m_MaxGirderSpacing;

   virtual BOOL OnRButtonHitRowCol(ROWCOL nHitRow,ROWCOL nHitCol,ROWCOL nDragRow,ROWCOL nDragCol,CPoint point,UINT nFlags,WORD nHitState);
   BOOL OnValidateCell(ROWCOL nRow, ROWCOL nCol);
   virtual void DisplayWarningText() override;

   // Returns true if strText is a valid spacing for column nCol. Otherwise, returns false and strMsg has the reason.
   bool IsValidSpacing(ROWCOL nCol,const CString& strText,CString& strMsg) const;

   // Returns true if the cell being edited has an invalid value. strMsg has the reason.
   bool HasInvalidEdit(CString& strMsg);

   CString m_strInvalidMsg; // message to display after the grid loses focus with an invalid value
   bool m_bDisplayingWarning = false; // true while a warning message is displayed

   BOOL OnEndEditing(ROWCOL nRow,ROWCOL nCol);

   // Saves the edit in progress. Returns false if the value isn't valid.
   bool CommitEdit();
};

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Developer Studio will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_GIRDERSPACINGGRID_H_INCLUDED_)

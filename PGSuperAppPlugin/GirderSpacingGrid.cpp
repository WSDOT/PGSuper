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

// GirderSpacingGrid.cpp : implementation file
//

#include "stdafx.h"
#include "resource.h"
#include "GirderSpacingGrid.h"

#include "PGSuperDoc.h"
#include "PGSuperUnits.h"

#include <IFace/Tools.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace\BeamFactory.h>

#include <PsgLib\BridgeDescription2.h>
#include <algorithm>


GRID_IMPLEMENT_REGISTER(CGirderSpacingGrid, CS_DBLCLKS, 0, 0, 0);

// These messages are posted so they are processed after the focus is finished changing
#define WM_SHOW_INVALID_SPACING   (WM_APP + 1) // display the message for an invalid value
#define WM_SELECT_INVALID_SPACING (WM_APP + 2) // return to the invalid value and select it

void DDV_SpacingGrid(CDataExchange* pDX,int nIDC,CGirderSpacingGrid* pGrid)
{
   if (!pDX->m_bSaveAndValidate )
      return;

   pDX->PrepareCtrl(nIDC);
   if ( !pGrid->ValidateGirderSpacing() )
   {
      pDX->Fail();
   }
}


class CSpacingGroupData : public CGXAbstractUserAttribute
{
public:
   CSpacingGroupData(GirderIndexType firstGdrIdx,GirderIndexType lastGdrIdx)
   {
      m_FirstGirderIdx = firstGdrIdx;
      m_LastGirderIdx  = lastGdrIdx;
   }

   virtual CGXAbstractUserAttribute* Clone() const
   {
      return new CSpacingGroupData(m_FirstGirderIdx,m_LastGirderIdx);
   }

   GirderIndexType m_FirstGirderIdx;
   GirderIndexType m_LastGirderIdx;
};

/////////////////////////////////////////////////////////////////////////////
// CGirderSpacingGrid

CGirderSpacingGrid::CGirderSpacingGrid()
{
//   RegisterClass();
   m_pGirderGroup = nullptr;
   m_bEnabled = TRUE;
}

CGirderSpacingGrid::~CGirderSpacingGrid()
{
}

BEGIN_MESSAGE_MAP(CGirderSpacingGrid, CGXGridWnd)
	//{{AFX_MSG_MAP(CGirderNameGrid)
		// NOTE - the ClassWizard will add and remove mapping macros here.
	ON_COMMAND(IDC_EXPAND, OnExpand)
	ON_COMMAND(IDC_JOIN, OnJoin)
	//}}AFX_MSG_MAP
   ON_WM_KILLFOCUS()
   ON_MESSAGE(WM_SHOW_INVALID_SPACING, OnShowInvalidSpacing)
   ON_MESSAGE(WM_SELECT_INVALID_SPACING, OnSelectInvalidSpacing)
END_MESSAGE_MAP()

void CGirderSpacingGrid::SetPierSkewAngle(Float64 skewAngle)
{
   m_PierSkewAngle = skewAngle;
   UpdateGrid();
}

bool CGirderSpacingGrid::InputSpacing() const
{
   // returns true if spacing should be input.
   // there is no need for input if min/max values are the same
   ATLASSERT(m_MinGirderSpacing.size() == m_MaxGirderSpacing.size());
   std::vector<Float64>::const_iterator minIter, maxIter;
   for ( minIter  = m_MinGirderSpacing.begin(), maxIter  = m_MaxGirderSpacing.begin();
         minIter != m_MinGirderSpacing.end() && maxIter != m_MaxGirderSpacing.end();
         minIter++, maxIter++ )
   {
      Float64 v = (*maxIter) - (*minIter);
      if ( !IsZero(v) )
         return true;
   }

   return false;
}

/////////////////////////////////////////////////////////////////////////////
// CGirderSpacingGrid message handlers
void CGirderSpacingGrid::CustomInit()
{
	Initialize( );

   GetParam()->EnableUndo(FALSE);

		// Turn off selecting whole columns when clicking on a column header
	GetParam()->EnableSelection((WORD) (GX_SELFULL & ~GX_SELTABLE & ~GX_SELROW));

   // no row moving
	GetParam()->EnableMoveRows(FALSE);
   GetParam()->EnableMoveCols(FALSE);

   UpdateGrid();

   // don't allow users to resize grids
   GetParam( )->EnableTrackColWidth(0); 
   GetParam( )->EnableTrackRowHeight(0); 

	EnableIntelliMouse();

   EnableGridToolTips();

   // Don't use SetAutoSize(TRUE). When the text being typed wraps, Objective Grid resizes and
   // redraws the row during the edit control's EN_CHANGE notification. This can destroy and
   // recreate the edit control while Windows is still using it, which causes a crash.
   SetStyleRange(CGXRange(0,0,GetRowCount(),GetColCount()),
      CGXStyle()
      .SetWrapText(TRUE)
      .SetUserAttribute(GX_IDS_UA_TOOLTIPTEXT,_T("To regroup girder spacing, select column headings, right click over the grid, and select Expand or Join from the menu"))
      );
	
   GetParam()->EnableUndo(TRUE);

	SetFocus();
}

void CGirderSpacingGrid::InitializeGridData(CGirderSpacing2* pGirderSpacing,CGirderGroupData* pGirderGroup,pgsTypes::PierFaceType pierFace,PierIndexType pierIdx,Float64 skewAngle,bool bAbutment,pgsTypes::SupportedDeckType deckType)
{
   m_PierSkewAngle = skewAngle;

   m_pGirderSpacing = pGirderSpacing;
   m_pGirderGroup   = pGirderGroup;
   m_PierFace       = pierFace;

   m_PierIdx   = pierIdx;
   m_bAbutment = bAbutment;

   m_DeckType = deckType;
}

void CGirderSpacingGrid::UpdateGrid()
{
   if ( GetSafeHwnd() == nullptr )
      return; // grid isn't ready for filling

   if ( m_pGirderGroup == nullptr )
      return; // not associated with a group

   // Objective Grid can't add or remove columns while a cell has an invalid value. If the number of
   // columns doesn't match the spacing groups, the rest of this method won't work correctly.
   CString strInvalidMsg;
   if ( HasInvalidEdit(strInvalidMsg) )
   {
      TransferCurrentCell(FALSE); // reverts to the current value
   }

	GetParam()->EnableUndo(FALSE);
   GetParam()->SetLockReadOnly(FALSE);

   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   pgsTypes::SupportedBeamSpacing spacingType = m_pGirderGroup->GetBridgeDescription()->GetGirderSpacingType();
   bool bUseSameNumGirdersInAllGroups = m_pGirderGroup->GetBridgeDescription()->UseSameNumberOfGirdersInAllGroups();

   const WBFL::Units::LengthData& spacingUnit = IsGirderSpacing(spacingType) // if
                                        ? pDisplayUnits->GetXSectionDimUnit()     // then (girder spacing)
                                        : pDisplayUnits->GetComponentDimUnit();   // else (joint spacing)

   GroupIndexType nSpacingGroups = m_pGirderSpacing->GetSpacingGroupCount();
   GirderIndexType nGirders      = m_pGirderSpacing->GetSpacingCount() + 1;
   ATLASSERT(nGirders == m_pGirderGroup->GetGirderCount());

   // get the pier direction so the allowable girder spacing can be skew corrected
   Float64 skewCorrection;
   if ( m_pGirderSpacing->GetMeasurementType() == pgsTypes::NormalToItem )
   {
      skewCorrection = 1;
   }
   else
   {
      skewCorrection = fabs(1/cos(m_PierSkewAngle));
   }


   const ROWCOL num_rows = 2;
   const ROWCOL num_cols = ROWCOL(nSpacingGroups);

   // Objective Grid saves the edit in progress when columns are added or removed. The groups have
   // already changed so it would be saved in the wrong group and call this method recursively.
   // Callers should save the edit before changing the groups. If there is still an edit, discard it.
   if ( GetColCount() != num_cols && IsCurrentCell() && IsActiveCurrentCell() )
   {
      TransferCurrentCell(FALSE);
   }

   SetRowCount(num_rows);
	SetColCount(num_cols);

   // disable left side
	SetStyleRange(CGXRange(0,0,num_rows,0), CGXStyle()
			.SetControl(GX_IDS_CTRL_HEADER)
			.SetEnabled(FALSE)          // disables usage as current cell
		);

   m_MinGirderSpacing.clear();
   m_MaxGirderSpacing.clear();
   for ( GroupIndexType grpIdx = 0; grpIdx < nSpacingGroups; grpIdx++ )
   {
      Float64 spacing;
      GirderIndexType firstGdrIdx, lastGdrIdx;
      m_pGirderSpacing->GetSpacingGroup(grpIdx,&firstGdrIdx,&lastGdrIdx,&spacing);

      // if this is the last group and the girder spacing is uniform but the number of girders is different
      // in every group then the last girder index needs to be forced to nGirders-1
      if ( grpIdx == nSpacingGroups-1 && 
          ( IsBridgeSpacing(spacingType) || !bUseSameNumGirdersInAllGroups) )
      {
         lastGdrIdx = nGirders-1;
      }

      CString strHeading;
      if ( firstGdrIdx == lastGdrIdx )
      {
         strHeading.Format(_T("%s (%s)"),LABEL_GIRDER(firstGdrIdx),spacingUnit.UnitOfMeasure.UnitTag().c_str());
      }
      else
      {
         strHeading.Format(_T("%s-%s (%s)"),LABEL_GIRDER(firstGdrIdx),LABEL_GIRDER(lastGdrIdx),spacingUnit.UnitOfMeasure.UnitTag().c_str());
      }

      CSpacingGroupData spacingGroupData(firstGdrIdx,lastGdrIdx);

      SetStyleRange(CGXRange(0,ROWCOL(grpIdx+1)), CGXStyle()
         .SetHorizontalAlignment(DT_CENTER)
         .SetEnabled(FALSE)
         .SetValue(strHeading)
         .SetUserAttribute(0,spacingGroupData)
         );

      // get valid girder spacing for this group
      // need average spacing of each pair of adjacent girders in the group
      Float64 minGirderSpacing = -MAX_GIRDER_SPACING;
      Float64 maxGirderSpacing =  MAX_GIRDER_SPACING;
      for ( GirderIndexType gdrIdx = firstGdrIdx; gdrIdx < lastGdrIdx; gdrIdx++ )
      {
         std::array<Float64, 2> minSpacing, maxSpacing;
         for (int i = 0; i < 2; i++)
         {
            const GirderLibraryEntry* pGdrEntry = m_pGirderGroup->GetGirderLibraryEntry(gdrIdx+i);
            const auto& dimensions = pGdrEntry->GetDimensions();
            auto factory = pGdrEntry->GetBeamFactory();

            factory->GetAllowableSpacingRange(dimensions, m_DeckType, spacingType, &minSpacing[i], &maxSpacing[i]);
            minSpacing[i] *= skewCorrection;
            maxSpacing[i] *= skewCorrection;
         }

         Float64 minGS = 0.5 * (minSpacing[0] + minSpacing[1]);
         Float64 maxGS = 0.5 * (maxSpacing[0] + maxSpacing[1]);

         minGirderSpacing = Max(minGirderSpacing,minGS);
         maxGirderSpacing = Min(maxGirderSpacing,maxGS);
      } // girder loop

      m_MinGirderSpacing.push_back(minGirderSpacing);
      m_MaxGirderSpacing.push_back(maxGirderSpacing);

      ATLASSERT( minGirderSpacing <= maxGirderSpacing );

      spacing = std::clamp(spacing, minGirderSpacing, Max(minGirderSpacing, maxGirderSpacing));
      m_pGirderSpacing->SetGirderSpacing(grpIdx,spacing);


      CString strSpacing;
      strSpacing.Format(_T("%s"),FormatDimension(spacing,spacingUnit,false));
      SetStyleRange(CGXRange(1,ROWCOL(grpIdx+1)), CGXStyle()
         .SetHorizontalAlignment(DT_RIGHT)
         .SetEnabled(TRUE)
         .SetReadOnly(FALSE)
         .SetInterior(::GetSysColor(COLOR_WINDOW))
         .SetTextColor(::GetSysColor(COLOR_WINDOWTEXT))
         .SetValue( strSpacing )
         );

      if (maxGirderSpacing < MAX_GIRDER_SPACING)
      {
         strSpacing.Format(_T("%s - %s"), 
            FormatDimension(minGirderSpacing,spacingUnit,false),
            FormatDimension(maxGirderSpacing,spacingUnit,false));
      }
      else
      {
         strSpacing.Format(_T("%s or more"), 
            FormatDimension(minGirderSpacing,spacingUnit,false));
      }

      SetStyleRange(CGXRange(2,ROWCOL(grpIdx+1)), CGXStyle()
         .SetHorizontalAlignment(DT_RIGHT)
         .SetEnabled(FALSE)
         .SetReadOnly(TRUE)
         .SetInterior(::GetSysColor(COLOR_BTNFACE))
         .SetTextColor(::GetSysColor(COLOR_WINDOWTEXT))
         .SetValue( strSpacing )
         );
   } // group loop

   CString strPier;
   strPier.Format(_T("%s"), pgsPierLabel::CreatePierLabel(*(m_pGirderGroup->GetBridgeDescription()), m_PierIdx).c_str() );

   SetStyleRange(CGXRange(0,0), CGXStyle()
      .SetHorizontalAlignment(DT_CENTER)
      .SetEnabled(FALSE)
      .SetValue(strPier)
      );

   SetStyleRange(CGXRange(1,0), CGXStyle()
      .SetHorizontalAlignment(DT_CENTER)
      .SetEnabled(FALSE)
      .SetValue(m_PierFace == pgsTypes::Ahead ? _T("Ahead") : _T("Back"))
      );

   SetStyleRange(CGXRange(2,0), CGXStyle()
      .SetHorizontalAlignment(DT_CENTER)
      .SetEnabled(FALSE)
      .SetValue(_T("Allowable"))
      );

   // make it so that text fits correctly in header row
   ResizeColWidthsToFit(CGXRange(0,0,num_rows,num_cols),FALSE);

   // this will get the styles of all the cells to be correct if the size of the grid changed
   Enable(m_bEnabled);

   GetParam()->SetLockReadOnly(TRUE);
	GetParam()->EnableUndo(TRUE);
}

BOOL CGirderSpacingGrid::OnRButtonHitRowCol(ROWCOL nHitRow,ROWCOL nHitCol,ROWCOL nDragRow,ROWCOL nDragCol,CPoint point,UINT nFlags,WORD nHitState)
{
   if ( nHitState & GX_HITSTART )
      return TRUE;

   if ( nHitCol != 0 && m_bEnabled)
   {
      CRowColArray selCols;
      ROWCOL nSelected = GetSelectedCols(selCols);

      if ( 0 < nSelected )
      {
         CMenu menu;
         VERIFY( menu.LoadMenu(IDR_GIRDER_GRID_CONTEXT) );
         ClientToScreen(&point);
         menu.GetSubMenu(0)->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, point.x, point.y, this);

         return TRUE;
      }
   }

   return FALSE;
}

bool CGirderSpacingGrid::CommitEdit()
{
   // Keep the selected columns selected
   return TransferCurrentCell(TRUE,GX_UPDATENOW | GX_NOSELECTRANGE) ? true : false;
}

void CGirderSpacingGrid::OnExpand()
{
   CRowColArray selCols;
   ROWCOL nSelCols = GetSelectedCols(selCols);

   if ( nSelCols == 0 )
      return;

   // Save the edit in progress before the groups change. Otherwise, it is saved when UpdateGrid changes
   // the number of columns. That would save it in the wrong group and call UpdateGrid recursively.
   if ( !CommitEdit() )
      return; // the value isn't valid

   if ( nSelCols == GetColCount() )
   {
      m_pGirderSpacing->ExpandAll();
   }
   else
   {
      for ( int i = nSelCols-1; 0 <= i; i-- )
      {
         ROWCOL col = selCols[i];
         GroupIndexType grpIdx = GroupIndexType(col-1);

         m_pGirderSpacing->Expand(grpIdx);
      }
   }

   UpdateGrid();
}

void CGirderSpacingGrid::OnJoin()
{
   CRowColArray selLeftCols,selRightCols;
   GetSelectedCols(selLeftCols,selRightCols,FALSE,FALSE);
   ROWCOL nSelRanges = (ROWCOL)selLeftCols.GetSize();
   if ( nSelRanges == 0 )
      return;

   // Save the edit in progress before the groups change. Otherwise, it is saved when UpdateGrid changes
   // the number of columns. That would save it in the wrong group and call UpdateGrid recursively.
   if ( !CommitEdit() )
      return; // the value isn't valid

   for (ROWCOL i = 0; i < nSelRanges; i++ )
   {
      ROWCOL firstCol = selLeftCols[i];
      ROWCOL lastCol  = selRightCols[i];

      CGXStyle firstColStyle, lastColStyle;
      GetStyleRowCol(0,firstCol,firstColStyle);
      GetStyleRowCol(0,lastCol, lastColStyle);

      const CSpacingGroupData& firstColUserData = dynamic_cast<const CSpacingGroupData&>(firstColStyle.GetUserAttribute(0));
      const CSpacingGroupData& lastColUserData  = dynamic_cast<const CSpacingGroupData&>(lastColStyle.GetUserAttribute(0));

      GirderIndexType firstGdrIdx = firstColUserData.m_FirstGirderIdx;
      GirderIndexType lastGdrIdx  = lastColUserData.m_LastGirderIdx;

      m_pGirderSpacing->Join(firstGdrIdx,lastGdrIdx,firstGdrIdx);
   }

   UpdateGrid();
}

void CGirderSpacingGrid::Enable(BOOL bEnable)
{
   m_bEnabled = bEnable;

	GetParam()->EnableUndo(FALSE);
   GetParam()->SetLockReadOnly(FALSE);

   CGXStyle style;
   CGXRange range;
   if ( bEnable )
   {
      // Girder/Joint Spacing

      style.SetEnabled(TRUE)
           .SetReadOnly(FALSE)
           .SetInterior(::GetSysColor(COLOR_WINDOW))
           .SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));

      if ( 0 < GetColCount() )
      {
         for ( ROWCOL col = 1; col <= GetColCount(); col++ )
         {
            // all of the spacing values
            range = CGXRange(1,col);
            if ( IsEqual(m_MinGirderSpacing[col-1],m_MaxGirderSpacing[col-1]) )
            {
               // disable if there isn't a "range" of input
               style.SetEnabled(FALSE)
                    .SetReadOnly(TRUE)
                    .SetInterior(::GetSysColor(COLOR_BTNFACE))
                    .SetTextColor(::GetSysColor(COLOR_WINDOWTEXT));
            }

            SetStyleRange(range,style);
         }
      }

      // Column Headings
      style.SetInterior(::GetSysColor(COLOR_BTNFACE))
           .SetEnabled(FALSE)
           .SetReadOnly(TRUE);

      // across the top
      range = CGXRange(0,0,0,GetColCount());
      SetStyleRange(range,style);

      // the "Ahead/Back" box
      range = CGXRange(1,0);
      SetStyleRange(range,style);

      // the "Allowable" box + the actual allowable spacing cells
      range = CGXRange(2,0,2,GetColCount());
      SetStyleRange(range,style);
   }
   else
   {
      style.SetEnabled(FALSE)
           .SetReadOnly(TRUE)
           .SetInterior(::GetSysColor(COLOR_BTNFACE))
           .SetTextColor(::GetSysColor(COLOR_GRAYTEXT));

      range = CGXRange(0,0,GetRowCount(),GetColCount());
      SetStyleRange(range,style);
   }


   GetParam()->SetLockReadOnly(TRUE);
   GetParam()->EnableUndo(FALSE);
}

BOOL CGirderSpacingGrid::ValidateGirderSpacing()
{
   ROWCOL nCols = GetColCount();
   for ( ROWCOL col = 1; col <= nCols; col++ )
   {
      // if the cell is being edited, its new value hasn't been stored in the grid yet
      CString strText;
      if ( IsCurrentCell(1,col) && IsActiveCurrentCell() )
      {
         GetControl(1,col)->GetCurrentText(strText);
      }
      else
      {
         strText = GetValueRowCol(1,col);
      }

      CString strMsg;
      if ( !IsValidSpacing(col,strText,strMsg) )
      {
         m_strInvalidMsg.Empty(); // don't display the message again if it is waiting to be displayed
         SetWarningText(strMsg);
         DisplayWarningText();
         return FALSE;
      }
   }

   return TRUE;
}

void CGirderSpacingGrid::DiscardEdit()
{
   m_strInvalidMsg.Empty();

   if ( GetSafeHwnd() && GetParam() ) // GetParam() is nullptr if the grid hasn't been initialized
   {
      TransferCurrentCell(FALSE); // reverts to the current value
   }
}

void CGirderSpacingGrid::OnKillFocus(CWnd* pNewWnd)
{
   // When the Cancel button is clicked, the grid loses focus and validates the current cell
   // before the page's OnCancel is called. Cancel discards all changes, including invalid
   // input, so discard the edit first so there isn't anything to validate.
   // This grid is on a property page. The Cancel button is on the property sheet.
   CWnd* pPage = GetParent();
   CWnd* pSheet = (pPage ? pPage->GetParent() : nullptr);
   CWnd* pCancel = (pSheet ? pSheet->GetDlgItem(IDCANCEL) : nullptr);
   if ( pNewWnd && pCancel && pNewWnd->GetSafeHwnd() == pCancel->GetSafeHwnd() )
   {
      DiscardEdit();
   }

   CGXGridWnd::OnKillFocus(pNewWnd);

   // Objective Grid doesn't display the warning text when the grid loses focus. Don't display a message
   // or change the focus while the focus is changing. Post a message to do it later.
   // Ignore the focus change caused by displaying a warning.
   CString strMsg;
   if ( !m_bDisplayingWarning && pNewWnd && pNewWnd != this && !IsChild(pNewWnd) && HasInvalidEdit(strMsg) )
   {
      SetWarningText(nullptr);
      m_strInvalidMsg = strMsg;
      PostMessage(WM_SHOW_INVALID_SPACING);
   }
}

LRESULT CGirderSpacingGrid::OnShowInvalidSpacing(WPARAM wParam,LPARAM lParam)
{
   if ( !m_strInvalidMsg.IsEmpty() )
   {
      // Display the message even if the grid was updated and the invalid value is gone,
      // otherwise the value changes without the user knowing why.
      CString strMsg(m_strInvalidMsg);
      m_strInvalidMsg.Empty();
      SetWarningText(strMsg);
      DisplayWarningText();
   }

   return 0;
}

void CGirderSpacingGrid::DisplayWarningText()
{
   m_bDisplayingWarning = true;
   CGXGridWnd::DisplayWarningText();
   m_bDisplayingWarning = false;

   // Like DDV, return to the invalid value and select it so it is ready to be edited.
   // Objective Grid or the dialog can change the focus after this method returns so do this later.
   CString strMsg;
   if ( HasInvalidEdit(strMsg) )
   {
      PostMessage(WM_SELECT_INVALID_SPACING);
   }
}

LRESULT CGirderSpacingGrid::OnSelectInvalidSpacing(WPARAM wParam,LPARAM lParam)
{
   CString strMsg;
   if ( IsWindowVisible() && HasInvalidEdit(strMsg) )
   {
      ROWCOL nRow, nCol;
      GetCurrentCell(nRow,nCol);
      ScrollCellInView(nRow,nCol);

      // make sure the cell is drawn because that is when Objective Grid shows its edit control
      CGXControl* pControl = GetControl(nRow,nCol);
      SetFocus();
      pControl->Refresh();
      UpdateWindow();

      CWnd* pEdit = pControl->GetWndPtr();
      if ( pEdit && pEdit->GetSafeHwnd() )
      {
         pEdit->SetFocus();
         pEdit->SendMessage(EM_SETSEL,0,-1); // select all
      }
   }

   return 0;
}

bool CGirderSpacingGrid::HasInvalidEdit(CString& strMsg)
{
   ROWCOL nRow, nCol;
   if ( GetSafeHwnd() == nullptr || GetParam() == nullptr || !GetCurrentCell(nRow,nCol) || !IsActiveCurrentCell() )
   {
      return false;
   }

   if ( nRow != 1 || nCol < 1 || m_MinGirderSpacing.size() < nCol )
   {
      return false; // not a spacing value
   }

   CGXControl* pControl = GetControl(nRow,nCol);
   if ( !pControl->GetModify() )
   {
      return false;
   }

   CString strText;
   pControl->GetCurrentText(strText);
   return !IsValidSpacing(nCol,strText,strMsg);
}

BOOL CGirderSpacingGrid::OnValidateCell(ROWCOL nRow, ROWCOL nCol)
{
   // Validate the text in the edit control. The grid's value isn't updated until after the cell is
   // validated so GetValueRowCol returns the old value.
   CString strText;
   GetControl(nRow,nCol)->GetCurrentText(strText);

   CString strMsg;
   if ( !IsValidSpacing(nCol,strText,strMsg) )
   {
      // Leave the invalid value in the cell so it can be corrected. Objective Grid displays this message
      // when moving to another cell. See OnKillFocus for when the grid loses focus.
      SetWarningText(strMsg);
      return FALSE;
   }

	return CGXGridWnd::OnValidateCell(nRow, nCol);
}

bool CGirderSpacingGrid::IsValidSpacing(ROWCOL nCol,const CString& strText,CString& strMsg) const
{
   pgsTypes::SupportedBeamSpacing spacingType = m_pGirderGroup->GetBridgeDescription()->GetGirderSpacingType();

   Float64 spacing = _tstof(strText); // returns zero if error
   if ( spacing <= 0 )
   {
      if ( IsGirderSpacing(spacingType) )
      {
         strMsg = _T("Invalid girder spacing value");
         return false;
      }
      else
      {
         // zero is a valid joint spacing so let it go... if text string is not a number, it will be treated as zero for joints
         if ( !IsZero(spacing) )
         {
            strMsg = _T("Invalid joint spacing value");
            return false;
         }
      }
   }

   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   if (IsJointSpacing(spacingType))
   {
      spacing = WBFL::Units::ConvertToSysUnits(spacing, pDisplayUnits->GetComponentDimUnit().UnitOfMeasure);
   }
   else
   {
      spacing = WBFL::Units::ConvertToSysUnits(spacing, pDisplayUnits->GetXSectionDimUnit().UnitOfMeasure);
   }
   Float64 minGirderSpacing = m_MinGirderSpacing[nCol - 1];
   Float64 maxGirderSpacing = m_MaxGirderSpacing[nCol - 1];
   if (IsLT(spacing, minGirderSpacing,0.001) || IsLT(maxGirderSpacing, spacing,0.001))
   {
      if (IsGirderSpacing(spacingType))
      {
         strMsg = _T("Girder spacing is out of range");
      }
      else
      {
         strMsg = _T("Joint spacing is out of range");
      }
      return false;
   }

   return true;
}

BOOL CGirderSpacingGrid::OnEndEditing(ROWCOL nRow,ROWCOL nCol)
{
   if ( nRow == 1 && 1 <= nCol )
   {
      
      auto pBroker = EAFGetBroker();

      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      CString strValue;
      GetCurrentCellControl()->GetCurrentText(strValue);

      Float64 spacing = _tstof(strValue);

      pgsTypes::SupportedBeamSpacing spacingType = m_pGirderSpacing->GetBridgeDescription()->GetGirderSpacingType();
      if ( IsGirderSpacing(spacingType) )
      {
         // girder spacing
         spacing = WBFL::Units::ConvertToSysUnits(spacing,pDisplayUnits->GetXSectionDimUnit().UnitOfMeasure);
      }
      else
      {
         // joint spacing
         spacing = WBFL::Units::ConvertToSysUnits(spacing,pDisplayUnits->GetComponentDimUnit().UnitOfMeasure);
      }

      m_pGirderSpacing->SetGirderSpacing(GroupIndexType(nCol-1),spacing);
      UpdateGrid();
   }

   return CGXGridWnd::OnEndEditing(nRow,nCol);
}

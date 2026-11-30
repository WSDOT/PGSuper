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

// TimelineGrid.cpp : implementation file
//

#include "stdafx.h"
#include "resource.h"
#include "TimelineGrid.h"
#include "TimelineEventDlg.h"

#include "EditTimelineDlg.h"
#include <PsgLib\TimelineManager.h>

#include <System\Tokenizer.h>


GRID_IMPLEMENT_REGISTER(CTimelineGrid, CS_DBLCLKS, 0, 0, 0);

/////////////////////////////////////////////////////////////////////////////
// CTimelineGrid

CTimelineGrid::CTimelineGrid()
{
//   RegisterClass();
}

CTimelineGrid::~CTimelineGrid()
{
}

BEGIN_MESSAGE_MAP(CTimelineGrid, CGXGridWnd)
	//{{AFX_MSG_MAP(CTimelineGrid)
		// NOTE - the ClassWizard will add and remove mapping macros here.
	//}}AFX_MSG_MAP
   ON_WM_KILLFOCUS()
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CTimelineGrid message handlers

void CTimelineGrid::CustomInit(BOOL bReadOnly)
{
   m_bReadOnly = bReadOnly;
// Initialize the grid. For CWnd based grids this call is // 
// essential. For view based grids this initialization is done 
// in OnInitialUpdate.
	Initialize( );
   GetParam()->EnableUndo(FALSE);

		// Turn off selecting whole columns when clicking on a column header
	GetParam()->EnableSelection((WORD) (GX_SELFULL & ~GX_SELTABLE & ~GX_SELCOL));

   // no row moving
	GetParam()->EnableMoveRows(FALSE);
   GetParam()->EnableMoveCols(FALSE);

   const int num_rows = 0;
   const int num_cols = 4;

	SetRowCount(num_rows);
	SetColCount(num_cols);

   ROWCOL col = 0;

   // disable left side
	SetStyleRange(CGXRange(0,0,num_rows,0), CGXStyle()
			.SetControl(GX_IDS_CTRL_HEADER)
			.SetEnabled(FALSE)          // disables usage as current cell
		);

   // set text along top row
	SetStyleRange(CGXRange(0,col++), CGXStyle()
         .SetWrapText(TRUE)
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetEnabled(FALSE)          // disables usage as current cell
         .SetValue(_T("Event"))
		);

	SetStyleRange(CGXRange(0,col++), CGXStyle()
         .SetWrapText(TRUE)
			.SetEnabled(FALSE)          // disables usage as current cell
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(_T("Occurrence\n(Day)"))
		);

	SetStyleRange(CGXRange(0,col++), CGXStyle()
         .SetWrapText(TRUE)
			.SetEnabled(FALSE)          // disables usage as current cell
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(_T("Elapsed Time\n(Days)"))
		);

	SetStyleRange(CGXRange(0,col++), CGXStyle()
         .SetWrapText(TRUE)
			.SetEnabled(FALSE)          // disables usage as current cell
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(_T("Description"))
		);

	SetStyleRange(CGXRange(0,col++), CGXStyle()
         .SetWrapText(TRUE)
			.SetEnabled(FALSE)          // disables usage as current cell
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(_T(""))
		);

   ResizeRowHeightsToFit(CGXRange(0,0,0,num_cols));
   ResizeColWidthsToFit(CGXRange(0,0,0,num_cols));

   // don't allow users to resize grids
   GetParam( )->EnableTrackColWidth(0); 
   GetParam( )->EnableTrackRowHeight(0); 

	EnableIntelliMouse();

   EnableGridToolTips();

   GetParam()->EnableUndo(TRUE);

	SetFocus();
}

void CTimelineGrid::Refresh()
{
   CRowColArray selection;
   ROWCOL nSelRows = GetSelectedRows(selection,TRUE);

   CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
   EventIndexType nEvents = pParent->m_TimelineManager.GetEventCount();

   if ( 0 < GetRowCount() )
   {
      RemoveRows(1,GetRowCount());
   }

   if ( nEvents == 0 )
   {
      return;
   }

   for ( EventIndexType eventIdx = 0; eventIdx < nEvents-1; eventIdx++ )
   {
      const CTimelineEvent* pTimelineEvent = pParent->m_TimelineManager.GetEventByIndex(eventIdx);
      const CTimelineEvent* pNextTimelineEvent = pParent->m_TimelineManager.GetEventByIndex(eventIdx+1);
      AddEvent(pTimelineEvent,pNextTimelineEvent);
   }
   const CTimelineEvent* pTimelineEvent = pParent->m_TimelineManager.GetEventByIndex(nEvents-1);
   AddEvent(pTimelineEvent,nullptr);

   ResizeColWidthsToFit(CGXRange(0,0,GetRowCount(),GetColCount()));

   for ( ROWCOL selIdx = 0; selIdx < nSelRows; selIdx++ )
   {
      ROWCOL row = selection.GetAt(selIdx);
      SelectRange(CGXRange().SetRows(row));
   }
}

void CTimelineGrid::AddEvent(const CTimelineEvent* pTimelineEvent,const CTimelineEvent* pNextTimelineEvent)
{
   ROWCOL row = GetRowCount()+1;

   GetParam()->EnableUndo(FALSE);
   InsertRows(row,1);

   ROWCOL col = 0;

   CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
   EventIndexType eventIdx = IndexType(row-1);

	SetStyleRange(CGXRange(row,col++), CGXStyle()
         .SetHorizontalAlignment(DT_CENTER)
         .SetVerticalAlignment(DT_VCENTER)
			.SetEnabled(FALSE)          // disables usage as current cell
		);

   SetStyleRange(CGXRange(row,col++), CGXStyle()
         .SetHorizontalAlignment(DT_RIGHT)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(pTimelineEvent->GetDay())
         .SetEnabled(m_bReadOnly ? FALSE : TRUE)
         .SetInterior(m_bReadOnly ? ::GetSysColor(COLOR_BTNFACE): ::GetSysColor(COLOR_WINDOW) )
         .SetTextColor(m_bReadOnly ? ::GetSysColor(COLOR_GRAYTEXT) : ::GetSysColor(COLOR_WINDOWTEXT))
		);

   if ( pNextTimelineEvent )
   {
      Float64 elapsed_time = pNextTimelineEvent->GetDay() - pTimelineEvent->GetDay();
      SetStyleRange(CGXRange(row,col++), CGXStyle()
            .SetHorizontalAlignment(DT_RIGHT)
            .SetVerticalAlignment(DT_VCENTER)
			   .SetValue(elapsed_time)
            .SetEnabled(m_bReadOnly ? FALSE : TRUE)
            .SetInterior(m_bReadOnly ? ::GetSysColor(COLOR_BTNFACE): ::GetSysColor(COLOR_WINDOW) )
            .SetTextColor(m_bReadOnly ? ::GetSysColor(COLOR_GRAYTEXT) : ::GetSysColor(COLOR_WINDOWTEXT))
   		);
   }
   else
   {
      SetStyleRange(CGXRange(row,col++), CGXStyle()
            .SetHorizontalAlignment(DT_RIGHT)
            .SetVerticalAlignment(DT_VCENTER)
            .SetEnabled(FALSE)
            .SetInterior(::GetSysColor(COLOR_BTNFACE))
   		);
   }

	SetStyleRange(CGXRange(row,col++), CGXStyle()
         .SetHorizontalAlignment(DT_LEFT)
         .SetVerticalAlignment(DT_VCENTER)
			.SetValue(pTimelineEvent->GetDescription())
         .SetEnabled(m_bReadOnly ? FALSE : TRUE)
         .SetInterior(m_bReadOnly ? ::GetSysColor(COLOR_BTNFACE): ::GetSysColor(COLOR_WINDOW) )
         .SetTextColor(m_bReadOnly ? ::GetSysColor(COLOR_GRAYTEXT) : ::GetSysColor(COLOR_WINDOWTEXT))
		);

	SetStyleRange(CGXRange(row,col++), CGXStyle()
		.SetControl(GX_IDS_CTRL_PUSHBTN)
		.SetChoiceList(_T("Edit"))
		);

   GetParam()->EnableUndo(TRUE);
}

void CTimelineGrid::OnClickedButtonRowCol(ROWCOL nRow,ROWCOL nCol)
{
   if ( nCol != 4 )
      return;

   // We are editing an event
   CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
   EventIndexType eventIdx = (IndexType)(nRow-1);
   CTimelineEventDlg dlg(pParent->m_TimelineManager,eventIdx,TRUE,INVALID_INDEX,m_bReadOnly,this);
   if ( dlg.DoModal() == IDOK )
   {
      pParent->m_TimelineManager = dlg.m_TimelineManager;
      Refresh();
   }
}

void CTimelineGrid::RemoveEvents()
{
   GetParam()->EnableUndo(FALSE);

   CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();

   CRowColArray selection;
   ROWCOL nSelRows = GetSelectedRows(selection,TRUE);

   if ( nSelRows == 0 )
      return;

   // keep a copy in case we have to roll back
   CTimelineManager timelineManager = pParent->m_TimelineManager;

   for ( int i = nSelRows-1; 0 <= i; i-- ) // work backwords
   {
      ROWCOL row = selection.GetAt(i);
      EventIndexType eventIdx = IndexType(row-1);

      pParent->m_TimelineManager.RemoveEventByIndex(eventIdx);
   }

   RemoveRows(selection.GetAt(0),selection.GetAt(nSelRows-1));

   GetParam()->EnableUndo(TRUE);
}

void CTimelineGrid::DiscardEdit()
{
   TransferCurrentCell(FALSE); // reverts to the current value
}

void CTimelineGrid::OnKillFocus(CWnd* pNewWnd)
{
   // When the Cancel button is clicked, the grid loses focus and validates the current cell
   // before the dialog's OnCancel is called. Cancel discards all changes, including invalid
   // input, so discard the edit first so there isn't anything to validate.
   CWnd* pCancel = GetParent()->GetDlgItem(IDCANCEL);
   if ( pNewWnd && pCancel && pNewWnd->GetSafeHwnd() == pCancel->GetSafeHwnd() )
   {
      DiscardEdit();
   }

   CGXGridWnd::OnKillFocus(pNewWnd);
}

BOOL CTimelineGrid::OnValidateCell(ROWCOL nRow,ROWCOL nCol)
{
   if ( nCol == 1 )
   {
      // The day the event occurred changed...
      // Check to see if this event conflicts with its adjacent events... if so,
      // ask the user if the timeline should be adjusted.
      CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
      EventIndexType eventIdx = IndexType(nRow-1);

      CGXControl* pControl = GetControl(nRow,nCol);
      CString strDay;
      pControl->GetCurrentText(strDay);
      Float64 day;
      if ( !WBFL::System::Tokenizer::ParseDouble(strDay,&day) || day < 0 )
      {
         AfxMessageBox(_T("The day this event occurs must be zero or more"),MB_OK);
         TransferCurrentCell(FALSE); // reverts to the current value
         return FALSE; // don't change the cell
      }

      bool bDone = false;
      bool bAdjustTimeline = false; // first time adjusting the event day, don't adjust the timeline
      while ( !bDone )
      {
         // update the timeline. the result indicates if there was a problem
         int result = pParent->m_TimelineManager.AdjustDayByIndex(eventIdx,day,bAdjustTimeline);
         if ( result == TLM_SUCCESS )
         {
            bDone = true;
         }
         else
         {
            CString strProblem = pParent->m_TimelineManager.GetErrorMessage(result).c_str();
            CString strRemedy(_T("Should the timeline be adjusted to accomodate this event?"));

            CString strMsg;
            strMsg.Format(_T("%s\n\n%s"),strProblem,strRemedy);
            if ( AfxMessageBox(strMsg,MB_YESNO | MB_ICONQUESTION) == IDYES )
            {
               bAdjustTimeline = true; // user wants to adjust the timeline... the code will loop back to AdjustDayByIndex above
            }
            else
            {
               TransferCurrentCell(FALSE); // reverts to the current value
               return FALSE; // don't change the cell
            }
         }
      }
   }
   else if ( nCol == 2 )
   {
      // The elapsed time changed...
      // Reject bad values here, before the grid stores them. If they are rejected in OnEndEditing
      // the bad value has already been stored in the cell and canceling the edit won't remove it.
      CGXControl* pControl = GetControl(nRow,nCol);
      CString strElapsedTime;
      pControl->GetCurrentText(strElapsedTime);
      Float64 elapsed_time;
      if ( !WBFL::System::Tokenizer::ParseDouble(strElapsedTime,&elapsed_time) || elapsed_time < 0 )
      {
         AfxMessageBox(_T("Elapsed time must be zero or more"),MB_OK);
         TransferCurrentCell(FALSE); // reverts to the current value
         return FALSE; // don't change the cell
      }
   }

   return CGXGridWnd::OnValidateCell(nRow,nCol);
}

BOOL CTimelineGrid::OnEndEditing(ROWCOL nRow,ROWCOL nCol)
{
   // The function Refresh(), called below, causes recursion into
   // this function. To avoid that problem, we'll keep track if this
   // function has already been entered. The guard clears the flag
   // every time this function exits, including the early returns.
   if ( m_bIsEndingEdit )
      return TRUE;

   struct EndEditGuard
   {
      EndEditGuard(bool& bFlag) : m_bFlag(bFlag) { m_bFlag = true; }
      ~EndEditGuard() { m_bFlag = false; }
      bool& m_bFlag;
   } guard(m_bIsEndingEdit);

   if ( nCol == 1 )
   {
      // the event Occurrence day changed
      CString strDay = GetValueRowCol(nRow,nCol);
      Float64 day; 
      VERIFY(WBFL::System::Tokenizer::ParseDouble(strDay,&day));

      if ( day < 0 )
      {
         AfxMessageBox(_T("The day this event occurs must be zero or more"),MB_OK);
         return FALSE;
      }
      Refresh();
   }
   else if ( nCol == 2 )
   {
      CString strElapsedTime = GetValueRowCol(nRow,nCol);
      Float64 elapsed_time; 
      VERIFY(WBFL::System::Tokenizer::ParseDouble(strElapsedTime,&elapsed_time));

      if ( elapsed_time < 0 )
      {
         AfxMessageBox(_T("Elapsed time must be zero or more"),MB_OK);
         return FALSE;
      }

      CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
      EventIndexType thisEventIdx = IndexType(nRow-1);
      pParent->m_TimelineManager.SetElapsedTime(thisEventIdx,elapsed_time);

      Refresh();
   }
   else if ( nCol == 3 )
   {
      CEditTimelineDlg* pParent = (CEditTimelineDlg*)GetParent();
      EventIndexType eventIdx = IndexType(nRow-1);

      CString description = GetValueRowCol(nRow,nCol);
      pParent->m_TimelineManager.GetEventByIndex(eventIdx)->SetDescription(description);
   }

   return CGXGridWnd::OnEndEditing(nRow,nCol);
}

// the_connector_chat.h : main header file for the THE_CONNECTOR_CHAT application
//

#if !defined(AFX_THE_CONNECTOR_CHAT_H__0D0ADA4A_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_)
#define AFX_THE_CONNECTOR_CHAT_H__0D0ADA4A_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#ifndef __AFXWIN_H__
	#error include 'stdafx.h' before including this file for PCH
#endif

#include "resource.h"       // main symbols

/////////////////////////////////////////////////////////////////////////////
// CTheConnectorChatApp:
// See the_connector_chat.cpp for the implementation of this class
//

class CTheConnectorChatApp : public CWinApp
{
public:
	CTheConnectorChatApp();

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTheConnectorChatApp)
	public:
	virtual BOOL InitInstance();
	//}}AFX_VIRTUAL

// Implementation
	COleTemplateServer m_server;
		// Server object for document creation
	//{{AFX_MSG(CTheConnectorChatApp)
	afx_msg void OnAppAbout();
		// NOTE - the ClassWizard will add and remove member functions here.
		//    DO NOT EDIT what you see in these blocks of generated code !
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};


/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_THE_CONNECTOR_CHAT_H__0D0ADA4A_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_)

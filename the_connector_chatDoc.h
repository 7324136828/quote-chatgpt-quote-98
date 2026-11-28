// the_connector_chatDoc.h : interface of the CTheConnectorChatDoc class
//
/////////////////////////////////////////////////////////////////////////////

#if !defined(AFX_THE_CONNECTOR_CHATDOC_H__0D0ADA53_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_)
#define AFX_THE_CONNECTOR_CHATDOC_H__0D0ADA53_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000


class CTheConnectorChatDoc : public CDocument
{
protected: // create from serialization only
	CTheConnectorChatDoc();
	DECLARE_DYNCREATE(CTheConnectorChatDoc)

// Attributes
public:

// Operations
public:

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CTheConnectorChatDoc)
	public:
	virtual BOOL OnNewDocument();
	virtual void Serialize(CArchive& ar);
	//}}AFX_VIRTUAL

// Implementation
public:
	virtual ~CTheConnectorChatDoc();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:

// Generated message map functions
protected:
	//{{AFX_MSG(CTheConnectorChatDoc)
		// NOTE - the ClassWizard will add and remove member functions here.
		//    DO NOT EDIT what you see in these blocks of generated code !
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

	// Generated OLE dispatch map functions
	//{{AFX_DISPATCH(CTheConnectorChatDoc)
		// NOTE - the ClassWizard will add and remove member functions here.
		//    DO NOT EDIT what you see in these blocks of generated code !
	//}}AFX_DISPATCH
	DECLARE_DISPATCH_MAP()
	DECLARE_INTERFACE_MAP()
};

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_THE_CONNECTOR_CHATDOC_H__0D0ADA53_C5BA_11F1_BC35_080027DC5FD0__INCLUDED_)

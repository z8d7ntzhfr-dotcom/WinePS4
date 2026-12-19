#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <exdisp.h>
#include <ole2.h>
#include <wchar.h>
#include <wctype.h>

enum { IDC_BACK = 1001, IDC_FORWARD, IDC_RELOAD, IDC_ADDRESS, IDC_GO };

static HWND browser_window;
static HWND address_edit;
static HRESULT (WINAPI *atl_get_control)( HWND, IUnknown ** );

static IWebBrowser2 *get_browser(void)
{
    IUnknown *control = NULL;
    IWebBrowser2 *browser = NULL;

    if (!atl_get_control || FAILED(atl_get_control( browser_window, &control )) || !control) return NULL;
    if (FAILED(IUnknown_QueryInterface( control, &IID_IWebBrowser2, (void **)&browser ))) browser = NULL;
    IUnknown_Release( control );
    return browser;
}

static void navigate(void)
{
    const int length = GetWindowTextLengthW( address_edit );
    WCHAR *input, *input_base, *url;
    IWebBrowser2 *browser;
    VARIANT target, flags, post, headers, address;
    HRESULT result;

    if (length <= 0) return;
    input_base = HeapAlloc( GetProcessHeap(), 0, (length + 1) * sizeof(*input_base) );
    url = HeapAlloc( GetProcessHeap(), 0, (length + 9) * sizeof(*url) );
    if (!input_base || !url)
    {
        HeapFree( GetProcessHeap(), 0, input_base );
        HeapFree( GetProcessHeap(), 0, url );
        MessageBoxW( NULL, L"Not enough memory to open the address.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        return;
    }

    input = input_base;
    GetWindowTextW( address_edit, input, length + 1 );
    while (*input && iswspace( *input )) input++;
    {
        WCHAR *end = input + lstrlenW( input );
        while (end > input && iswspace( end[-1] )) *--end = 0;
    }
    if (!*input)
    {
        HeapFree( GetProcessHeap(), 0, url );
        HeapFree( GetProcessHeap(), 0, input_base );
        return;
    }

    if (!_wcsnicmp( input, L"http://", 7 ) || !_wcsnicmp( input, L"https://", 8 ) ||
        !_wcsnicmp( input, L"file://", 7 ) || !_wcsnicmp( input, L"about:", 6 ))
        lstrcpyW( url, input );
    else
    {
        lstrcpyW( url, L"https://" );
        lstrcatW( url, input );
    }

    browser = get_browser();
    if (!browser)
    {
        MessageBoxW( NULL, L"The web view could not be started.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        goto done;
    }

    VariantInit( &target );
    VariantInit( &flags );
    VariantInit( &post );
    VariantInit( &headers );
    VariantInit( &address );
    V_VT( &address ) = VT_BSTR;
    V_BSTR( &address ) = SysAllocString( url );
    if (!V_BSTR( &address ))
    {
        MessageBoxW( NULL, L"Not enough memory to open the address.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        IWebBrowser2_Release( browser );
        goto done;
    }

    result = IWebBrowser2_Navigate2( browser, &address, &flags, &target, &post, &headers );
    VariantClear( &address );
    if (FAILED(result))
    {
        WCHAR message[128];
        wsprintfW( message, L"Could not open this address (0x%08lx).", (unsigned long)result );
        MessageBoxW( NULL, message, L"WinePS4-X Browser", MB_OK | MB_ICONERROR );
    }
    IWebBrowser2_Release( browser );

done:
    HeapFree( GetProcessHeap(), 0, url );
    HeapFree( GetProcessHeap(), 0, input_base );
}

static void browser_command(int command)
{
    IWebBrowser2 *browser = get_browser();
    HRESULT result = E_FAIL;

    if (!browser)
    {
        MessageBoxW( NULL, L"The web view could not be started.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        return;
    }
    switch (command)
    {
    case IDC_BACK: result = IWebBrowser2_GoBack( browser ); break;
    case IDC_FORWARD: result = IWebBrowser2_GoForward( browser ); break;
    case IDC_RELOAD: result = IWebBrowser2_Refresh( browser ); break;
    }
    IWebBrowser2_Release( browser );
    if (FAILED(result))
        MessageBoxW( NULL, L"There is no page to go back to, forward to, or reload.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONINFORMATION );
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_SIZE:
        if (browser_window && address_edit)
        {
            const int width = LOWORD( lparam );
            const int height = HIWORD( lparam );
            const int button_y = 8, button_h = 32, gap = 6, margin = 8;
            int x = margin;
            int address_width, content_height;
            if (width <= 0 || height <= 0) return 0;
            MoveWindow( GetDlgItem( hwnd, IDC_BACK ), x, button_y, 58, button_h, TRUE );
            x += 58 + gap;
            MoveWindow( GetDlgItem( hwnd, IDC_FORWARD ), x, button_y, 68, button_h, TRUE );
            x += 68 + gap;
            MoveWindow( GetDlgItem( hwnd, IDC_RELOAD ), x, button_y, 66, button_h, TRUE );
            x += 66 + gap;
            address_width = width - x - 68 - gap - margin;
            MoveWindow( address_edit, x, button_y, address_width > 1 ? address_width : 1, button_h, TRUE );
            MoveWindow( GetDlgItem( hwnd, IDC_GO ), width - 68 - margin, button_y, 68, button_h, TRUE );
            content_height = height - button_y - button_h - 2 * gap;
            MoveWindow( browser_window, margin, button_y + button_h + gap,
                        width > 2 * margin ? width - 2 * margin : 1, content_height > 1 ? content_height : 1,
                        TRUE );
        }
        return 0;
    case WM_COMMAND:
        if (HIWORD( wparam ) == BN_CLICKED)
        {
            switch (LOWORD( wparam ))
            {
            case IDC_BACK:
            case IDC_FORWARD:
            case IDC_RELOAD:
                browser_command( LOWORD( wparam ) );
                return 0;
            case IDC_GO:
                navigate();
                return 0;
            }
        }
        return 0;
    case WM_TIMER:
        if (wparam == 1 && GetFocus() != address_edit)
        {
            IWebBrowser2 *browser = get_browser();
            BSTR location = NULL;
            if (browser)
            {
                if (SUCCEEDED(IWebBrowser2_get_LocationURL( browser, &location )) && location)
                    SetWindowTextW( address_edit, location );
                SysFreeString( location );
                IWebBrowser2_Release( browser );
            }
        }
        return 0;
    case WM_DESTROY:
        KillTimer( hwnd, 1 );
        PostQuitMessage( 0 );
        return 0;
    }
    return DefWindowProcW( hwnd, message, wparam, lparam );
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, WCHAR *command_line, int show)
{
    BOOL (WINAPI *atl_init)( void );
    HMODULE atl;
    WNDCLASSW wc = { 0 };
    MSG message;
    HWND window;

    (void)previous;
    (void)command_line;
    if (FAILED(CoInitialize( NULL )))
    {
        MessageBoxW( NULL, L"COM could not be initialized.", L"WinePS4-X Browser", MB_OK | MB_ICONERROR );
        return 1;
    }
    atl = LoadLibraryW( L"atl.dll" );
    atl_init = atl ? (void *)GetProcAddress( atl, "AtlAxWinInit" ) : NULL;
    atl_get_control = atl ? (void *)GetProcAddress( atl, "AtlAxGetControl" ) : NULL;
    if (!atl_init || !atl_get_control || !atl_init())
    {
        MessageBoxW( NULL, L"Wine Gecko could not be initialized.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        if (atl) FreeLibrary( atl );
        CoUninitialize();
        return 1;
    }

    wc.lpfnWndProc = window_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW( NULL, (LPCWSTR)IDC_ARROW );
    wc.lpszClassName = L"WinePS4XBrowser";
    if (!RegisterClassW( &wc ))
    {
        MessageBoxW( NULL, L"The browser window could not be registered.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        FreeLibrary( atl );
        CoUninitialize();
        return 1;
    }

    window = CreateWindowW( wc.lpszClassName, L"WinePS4-X Browser", WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, 1100, 760, NULL, NULL, instance, NULL );
    if (!window)
    {
        MessageBoxW( NULL, L"The browser window could not be created.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        FreeLibrary( atl );
        CoUninitialize();
        return 1;
    }
    CreateWindowW( L"BUTTON", L"Back", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                   0, 0, 1, 1, window, (HMENU)(INT_PTR)IDC_BACK, instance, NULL );
    CreateWindowW( L"BUTTON", L"Forward", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                   0, 0, 1, 1, window, (HMENU)(INT_PTR)IDC_FORWARD, instance, NULL );
    CreateWindowW( L"BUTTON", L"Reload", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                   0, 0, 1, 1, window, (HMENU)(INT_PTR)IDC_RELOAD, instance, NULL );
    address_edit = CreateWindowW( L"EDIT", L"https://example.com",
                                  WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                                  0, 0, 1, 1, window, (HMENU)(INT_PTR)IDC_ADDRESS, instance, NULL );
    CreateWindowW( L"BUTTON", L"Go", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                   0, 0, 1, 1, window, (HMENU)(INT_PTR)IDC_GO, instance, NULL );
    browser_window = CreateWindowW( L"AtlAxWin", L"about:blank", WS_CHILD | WS_VISIBLE,
                                    0, 0, 1, 1, window, NULL, instance, NULL );
    if (!address_edit || !browser_window || !GetDlgItem( window, IDC_BACK ) ||
        !GetDlgItem( window, IDC_FORWARD ) || !GetDlgItem( window, IDC_RELOAD ) ||
        !GetDlgItem( window, IDC_GO ))
    {
        MessageBoxW( window, L"The address bar or web view could not be created.", L"WinePS4-X Browser",
                     MB_OK | MB_ICONERROR );
        DestroyWindow( window );
        FreeLibrary( atl );
        CoUninitialize();
        return 1;
    }

    ShowWindow( window, show );
    UpdateWindow( window );
    SetTimer( window, 1, 1000, NULL );
    navigate();
    while (GetMessageW( &message, NULL, 0, 0 ) > 0)
    {
        if (message.message == WM_KEYDOWN && message.wParam == VK_RETURN && GetFocus() == address_edit)
        {
            navigate();
            continue;
        }
        TranslateMessage( &message );
        DispatchMessageW( &message );
    }
    FreeLibrary( atl );
    CoUninitialize();
    return (int)message.wParam;
}

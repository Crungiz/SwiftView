#include "ExplorerHelper.h"
#include "MediaLoader.h"
#include <QDir>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <windows.h>
#include <exdisp.h>
#include <shlobj.h>
#include <shlwapi.h>
#endif

namespace ExplorerHelper {

static inline bool isSupportedMediaFast(const QString& path) {
    int dot = path.lastIndexOf(QLatin1Char('.'));
    if (dot < 0) return false;
    QString ext = path.mid(dot + 1).toLower();
    return MediaLoader::IMAGE_SET.contains(ext) ||
           MediaLoader::ANIM_SET.contains(ext) ||
           MediaLoader::VIDEO_SET.contains(ext);
}

#ifdef Q_OS_WIN
static QStringList extractFromBrowser(IDispatch* disp, const QString& normTarget) {
    QStringList matchedList;
    IWebBrowserApp* webApp = nullptr;
    if (SUCCEEDED(disp->QueryInterface(IID_PPV_ARGS(&webApp))) && webApp) {
        IServiceProvider* sp = nullptr;
        if (SUCCEEDED(webApp->QueryInterface(IID_PPV_ARGS(&sp))) && sp) {
            IShellBrowser* browser = nullptr;
            if (SUCCEEDED(sp->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser))) && browser) {
                IShellView* shellView = nullptr;
                if (SUCCEEDED(browser->QueryActiveShellView(&shellView)) && shellView) {
                    IFolderView2* folderView = nullptr;
                    if (SUCCEEDED(shellView->QueryInterface(IID_PPV_ARGS(&folderView))) && folderView) {
                        int itemCount = 0;
                        folderView->ItemCount(SVGIO_ALLVIEW, &itemCount);

                        if (itemCount > 0 && itemCount <= 500000) {
                            IShellItemArray* items = nullptr;
                            if (SUCCEEDED(folderView->Items(SVGIO_ALLVIEW | SVGIO_FLAG_VIEWORDER, IID_PPV_ARGS(&items))) && items) {
                                DWORD numItems = 0;
                                items->GetCount(&numItems);

                                QStringList candidateFiles;
                                candidateFiles.reserve(int(numItems));
                                bool foundTarget = false;

                                for (DWORD k = 0; k < numItems; ++k) {
                                    IShellItem* item = nullptr;
                                    if (SUCCEEDED(items->GetItemAt(k, &item)) && item) {
                                        PWSTR pszPath = nullptr;
                                        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &pszPath)) && pszPath) {
                                            QString itemPath = QDir::cleanPath(QString::fromWCharArray(pszPath));
                                            CoTaskMemFree(pszPath);

                                            if (!foundTarget && itemPath.compare(normTarget, Qt::CaseInsensitive) == 0) {
                                                foundTarget = true;
                                            }
                                            if (isSupportedMediaFast(itemPath)) {
                                                candidateFiles.append(itemPath);
                                            }
                                        }
                                        item->Release();
                                    }
                                }
                                items->Release();

                                if (foundTarget && !candidateFiles.isEmpty()) {
                                    matchedList = std::move(candidateFiles);
                                }
                            }
                        }
                        folderView->Release();
                    }
                    shellView->Release();
                }
                browser->Release();
            }
            sp->Release();
        }
        webApp->Release();
    }
    return matchedList;
}
#endif

QStringList getActiveExplorerMediaList(const QString& targetFile) {
#ifdef Q_OS_WIN
    QString normTarget = QDir::cleanPath(QFileInfo(targetFile).absoluteFilePath());
    if (normTarget.isEmpty()) return {};

    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool shouldUninit = SUCCEEDED(hrCom);

    QStringList matchedList;
    HWND fgHwnd = GetForegroundWindow();

    IShellWindows* shellWindows = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&shellWindows))) && shellWindows) {
        long count = 0;
        shellWindows->get_Count(&count);

        for (int pass = 0; pass < 2 && matchedList.isEmpty(); ++pass) {
            for (long i = count - 1; i >= 0; --i) {
                VARIANT vIdx;
                VariantInit(&vIdx);
                vIdx.vt = VT_I4;
                vIdx.lVal = i;

                IDispatch* disp = nullptr;
                if (FAILED(shellWindows->Item(vIdx, &disp)) || !disp) continue;

                if (pass == 0) {
                    IWebBrowserApp* webApp = nullptr;
                    SHANDLE_PTR hwnd = 0;
                    if (SUCCEEDED(disp->QueryInterface(IID_PPV_ARGS(&webApp))) && webApp) {
                        webApp->get_HWND(&hwnd);
                        webApp->Release();
                    }
                    HWND h = reinterpret_cast<HWND>(hwnd);
                    if (h != fgHwnd && h != GetAncestor(fgHwnd, GA_ROOT)) {
                        disp->Release();
                        continue;
                    }
                }

                matchedList = extractFromBrowser(disp, normTarget);
                disp->Release();
                if (!matchedList.isEmpty()) break;
            }
        }
        shellWindows->Release();
    }

    if (shouldUninit) CoUninitialize();
    return matchedList;
#else
    Q_UNUSED(targetFile);
    return {};
#endif
}

} // namespace ExplorerHelper

typedef unsigned short WCHAR;
typedef WCHAR *PWSTR;
typedef void *HINSTANCE;

__declspec(dllimport) PWSTR __stdcall GetCommandLineW(void);
__declspec(dllimport) HINSTANCE __stdcall GetModuleHandleW(PWSTR moduleName);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int exitCode);
int __stdcall wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR commandLine, int show);

static PWSTR skip_program_name(PWSTR commandLine)
{
  PWSTR p = commandLine;
  while (*p == ' ' || *p == '\t') p++;
  if (*p == '"') {
    p++;
    while (*p && *p != '"') p++;
    if (*p == '"') p++;
  } else {
    while (*p && *p != ' ' && *p != '\t') p++;
  }
  while (*p == ' ' || *p == '\t') p++;
  return p;
}

void __stdcall CrinklerEntry(void)
{
  PWSTR commandLine = skip_program_name(GetCommandLineW());
  HINSTANCE instance = GetModuleHandleW((PWSTR)0);
  ExitProcess((unsigned int)wWinMain(instance, (HINSTANCE)0, commandLine, 10));
}

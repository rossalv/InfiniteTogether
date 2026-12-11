import sys, pefile, re
p = pefile.PE(sys.argv[1])
sus = re.compile(r'Debug|Module32|EnumProcessModules|Toolhelp|VirtualQuery|VirtualProtect|NtQuery|GetModuleHandle|LoadLibrary|GetProcAddress|Thread|Crypt|Wintrust|CheckRemote|OutputDebug')
for imp in p.DIRECTORY_ENTRY_IMPORT:
    if imp.dll.decode().upper() in ('KERNEL32.DLL','USER32.DLL','ADVAPI32.DLL'):
        n=[i.name.decode() for i in imp.imports if i.name and sus.search(i.name.decode())]
        print(imp.dll.decode(), n)
for imp in p.DIRECTORY_ENTRY_DELAY_IMPORT:
    print("DELAY", imp.dll.decode(), [ (i.name or b'#').decode() for i in imp.imports][:25])
s=[x for x in p.sections if x.Name.startswith(b'.2k')][0]
d=s.get_data()
print(".2k raw size", s.SizeOfRawData, "chars", hex(s.Characteristics))
print(d[:256].hex(' '))
print(re.findall(rb'[\x20-\x7e]{5,}', d)[:40])
print("TLS callbacks:", hasattr(p,'DIRECTORY_ENTRY_TLS') and p.DIRECTORY_ENTRY_TLS.struct.AddressOfCallBacks)

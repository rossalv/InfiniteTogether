import sys, pefile, datetime
p = pefile.PE(sys.argv[1], fast_load=True)
p.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT'],pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT'],pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_DEBUG']])
fh=p.FILE_HEADER; oh=p.OPTIONAL_HEADER
print("Machine", hex(fh.Machine), "Magic", hex(oh.Magic), "Timestamp", datetime.datetime.utcfromtimestamp(fh.TimeDateStamp))
print("ImageBase", hex(oh.ImageBase), "DllChar", hex(oh.DllCharacteristics), "LargeAddrAware", bool(fh.Characteristics & 0x20))
print("Linker", oh.MajorLinkerVersion, oh.MinorLinkerVersion, "Subsys", oh.MajorSubsystemVersion, oh.MinorSubsystemVersion)
for s in p.sections: print("  sec", s.Name.rstrip(b'\0'), hex(s.VirtualAddress), hex(s.Misc_VirtualSize), "entropy %.2f"%s.get_entropy())
for d in getattr(p,'DIRECTORY_ENTRY_DEBUG',[]):
    e=d.entry
    if hasattr(e,'PdbFileName'): print("PDB", e.PdbFileName)
for imp in getattr(p,'DIRECTORY_ENTRY_IMPORT',[]):
    names=[ (i.name or b'#%d'%i.ordinal).decode() for i in imp.imports]
    print("IMPORT", imp.dll.decode(), len(names), ", ".join(names[:12]) + (" ..." if len(names)>12 else ""))
for imp in getattr(p,'DIRECTORY_ENTRY_DELAY_IMPORT',[]):
    print("DELAY", imp.dll.decode(), len(imp.imports))

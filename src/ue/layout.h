#pragma once

// Field offsets of Infinite's (heavily modified) UE3 core classes.
// Discovered at runtime by calibration (see objects.cpp / reflection.cpp), never hardcoded,
// and logged on every start so they can be recorded in docs/offsets.md.
namespace it::ue {

struct Layout {
  // UObject
  int obj_index = -1;  // INT Index into GObjects
  int obj_name = -1;   // FName {INT Index; INT Number}
  int obj_class = -1;  // UClass*
  int obj_outer = -1;  // UObject*
  // UField / UStruct
  int field_next = -1;       // UField* Next
  int struct_super = -1;     // UStruct* SuperField
  int struct_children = -1;  // UField* Children
  // UProperty
  int prop_offset = -1;     // INT Offset (into the owning object)
  int prop_elem_size = -1;  // INT ElementSize
};

Layout& L();

}  // namespace it::ue

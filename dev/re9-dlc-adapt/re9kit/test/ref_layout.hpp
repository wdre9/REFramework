// Extracted from REFramework (MIT, Copyright (c) 2019 praydog): RETypeDB.hpp / RETypeDefinition.hpp, pointers reduced to void*.
#pragma once
#include <cstdint>
#include <cstddef>
namespace tdb83 {
struct REMethodDefinition;
struct REMethodImpl;
struct REField;
struct REFieldImpl;
struct REProperty;
struct RETypeImpl;
struct REPropertyImpl;
struct REParameterDef;
struct REModule;

struct TDB {
    uint32_t magic;                             
    uint32_t version;                           
    uint32_t numTypes;                          
    uint32_t typesStartOfGenericsProbably;       // I think this is the index of the start of the generics list in the types array (or start of something else)
    
    uint32_t unk_int_tdb74;
    
    uint32_t numMethods;                        
    uint32_t numFields;                         
    uint32_t numTypeImpl;                       
    uint32_t numFieldImpl;                      
    uint32_t numMethodImpl;                     
    uint32_t numPropertyImpl;                   
    uint32_t numProperties;                     
    uint32_t numEvents;                         

    uint32_t numParams;                         
    uint32_t numAttributes;                     
    int32_t numInitData;                        
    uint32_t numAttributes2;                    
    uint32_t numInternStrings;   

    uint32_t unkNum; // added in TDB 82 (mhstories 3)

    uint32_t numModules;                        
    int32_t devEntry;                           
    int32_t appEntry;     
    
    uint32_t numStringPool;                     
    uint32_t numBytePool;                       

    void* modules;                           
    void* types;      
    void* typesImpl;          
    void* methods; 
    void* methodsImpl;    
    void* fields;                  
    void* fieldsImpl;          
    void* properties;         
    void* propertiesImpl;   
    void* events;                               
    void* params;       
    void* attributes; 
    void* initData;                 
    void* unk;
    void* attributes2;                
    void* stringPool;                      
    void* bytePool;                   
    void* internStrings;            
};

struct REModule {
    uint32_t guid[4];
    int32_t unk1;
    uint32_t unk2;
    uint16_t major;
    uint16_t minor;
    uint16_t build;
    uint16_t revision;
    uint32_t flags;
    int32_t assembly_name_offset; // string
    int32_t location_offset; // string
    uint32_t unk3;
    uint32_t module_name_offset; // string
    uint32_t unk4;
    int32_t types_count;
    int32_t types_start;
    int32_t methods_count;
    int32_t methods_start;
    int32_t method_instantiations_count;
    int32_t method_instantiations_start;
    int32_t member_references_count;
    int32_t member_references_start;
};
static_assert(sizeof(REModule) == 0x58);

#pragma pack(push, 4)
struct REParameterDef {
    uint16_t attributes_id;
    uint16_t init_data_index;
    uint32_t name_offset : 30;
    uint32_t modifier : 2;
    uint32_t type_id : 19;
    uint32_t flags : 13;
};

struct REMethodDefinition {
    uint32_t declaring_typeid : 19;
    uint32_t params_lo : 13;
    uint32_t impl_id : 19;
    uint32_t params_hi : 13;
    int32_t encoded_offset;
};
static_assert(sizeof(REMethodDefinition) == 0xC);

struct REMethodImpl {
    uint16_t attributes_id;
    int16_t vtable_index;
    uint16_t flags;
    uint16_t impl_flags;
    uint32_t name_offset;
};

struct RETypeImpl {
    // TODO: IFDEF PRAGMATA
    int64_t name_offset : 28; // 0x0
    int64_t namespace_offset : 28; // 0x4
    int32_t field_size; // 0x8
    int32_t static_field_size; // 0xc
    uint64_t unk_pad : 33; // 0x10
    uint64_t num_member_fields : 24; // 0x10
    uint64_t unk_pad_2 : 7; // 0x10
    uint16_t num_member_methods; // 0x18
    int16_t num_native_vtable; // 0x1a
    int16_t interface_id; // 0x1c
    char pad_1e[0x12];
};
static_assert(sizeof(RETypeImpl) == 0x30);
static_assert(offsetof(RETypeImpl, num_member_methods) == 0x18);

struct REProperty {
    uint64_t impl_id : 20;
    uint64_t getter : 22;
    uint64_t setter : 22;
};

struct REPropertyImpl {
    uint16_t flags;
    uint16_t attributes_id;
    int32_t name_offset;
};
#pragma pack(pop)

struct ParamList {
    uint16_t numParams; //0x0000
	uint16_t invokeID; //0x0002
	uint32_t returnType; //0x0004
	uint32_t params[1]; //0x0008
};

struct REField {
    uint64_t declaring_typeid : 19;
    uint64_t impl_id : 19;
    uint64_t field_typeid : 19;
    uint64_t init_data_hi : 6;
    uint64_t rest2 : 1;
};

struct REFieldImpl {
    uint16_t attributes_id;
    uint16_t unk : 1;
    uint16_t flags : 15;
    uint32_t offset : 26;
    uint32_t init_data_lo : 6;
    uint32_t name_offset : 28;
    uint32_t init_data_mid : 4;
};

struct GenericListData {
    uint32_t definition_typeid : 19;
    uint32_t num : 13;
    uint32_t types[1];
};
}
struct RETypeDefVersion83 {
    uint64_t index : 19;
    uint64_t parent_typeid : 19;
    uint64_t declaring_typeid : 19;
    uint64_t underlying_typeid : 7;

    uint64_t array_typeid_TBD : 19;
    uint64_t element_typeid_TBD : 19;

    uint64_t impl_index : 18;
    uint64_t system_typeid : 7;

    uint32_t type_flags;
    uint32_t size;
    uint32_t fqn_hash;
    uint32_t type_crc;
    uint64_t default_ctor : 22;
    uint64_t member_method : 22;
    uint64_t member_field : 20;
    uint32_t num_member_prop : 12;
    uint32_t member_prop : 19;

    uint32_t unk_data : 26;
    uint32_t object_type : 3;

    int64_t unk_data_before_generics : 26;
    int64_t generics : 26;
    int64_t interfaces : 12;
    void* type;
    void* managed_vt;

    uint64_t unk_new_tdb74_uint64;
};

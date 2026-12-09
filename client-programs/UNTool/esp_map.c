#include "esp_map.h"
#include "platform_sd.h"
#include <string.h>
#include <avr/pgmspace.h>

static char g_mapLine[80];
static const EspFlashLayout* g_layout;

static u8 is_space(char c){ return c==' ' || c=='\t' || c=='\r' || c=='\n'; }
static void skip_ws(const char** p){ while(is_space(**p)) (*p)++; }

static u8 hex_val(char c,u8* v){
	if(c>='0' && c<='9'){ *v=(u8)(c-'0'); return 1; }
	if(c>='a' && c<='f'){ *v=(u8)(c-'a'+10); return 1; }
	if(c>='A' && c<='F'){ *v=(u8)(c-'A'+10); return 1; }
	return 0;
}

static u8 parse_hex_u32(const char** p,u32* out){
	u32 v=0;
	u8 n=0;
	u8 x;
	if((*p)[0]=='0' && ((*p)[1]=='x' || (*p)[1]=='X'))
		*p+=2;
	while(hex_val(**p,&x)){
		v=(v<<4)|x;
		(*p)++;
		n++;
	}
	if(!n) return 0;
	*out=v;
	return 1;
}

static u8 parse_dec_u32(const char** p,u32* out){
	u32 v=0;
	u8 n=0;
	while(**p>='0' && **p<='9'){
		v=(v*10UL)+(u8)(**p-'0');
		(*p)++;
		n++;
	}
	if(!n) return 0;
	*out=v;
	return 1;
}

static u8 parse_addr_token(const char** p,u32* out){
	if((*p)[0]=='I' && (*p)[1]=='N' && (*p)[2]=='I' && (*p)[3]=='T'){
		*p+=4;
		*out=g_layout->init_data_addr;
		return 1;
	}
	if((*p)[0]=='B' && (*p)[1]=='L' && (*p)[2]=='A' && (*p)[3]=='N' && (*p)[4]=='K'){
		*p+=5;
		*out=g_layout->blank_addr;
		return 1;
	}
	return parse_hex_u32(p,out);
}

static u8 join_path_checked(char* out,const char* dir,const char* file){
	u8 n=0;
	while(*dir){
		if(n>=ESP_PATH_MAX-1) return 0;
		out[n++]=*dir++;
	}
	if(n && out[n-1]!='/'){
		if(n>=ESP_PATH_MAX-1) return 0;
		out[n++]='/';
	}
	while(*file && !is_space(*file)){
		if(n>=ESP_PATH_MAX-1) return 0;
		out[n++]=*file++;
	}
	out[n]=0;
	return 1;
}

static u8 trailing_ok(const char* p){
	skip_ws(&p);
	return (*p==0 || *p=='#');
}

typedef enum{
	PARSE_SKIP=0,
	PARSE_OK,
	PARSE_BAD,
	PARSE_PATH_TOO_LONG
} ParseLineResult;

static ParseLineResult parse_line(const char* dir,const char* line,EspMapEntry* e){
	const char* p=line;
	while(is_space(*p)) p++;
	if(!*p || *p=='#') return PARSE_SKIP;
	memset(e,0,sizeof(EspMapEntry));
	if(!parse_addr_token(&p,&e->addr)) return PARSE_BAD;
	if(!is_space(*p)) return PARSE_BAD;
	while(is_space(*p)) p++;
	if(!*p || *p=='#') return PARSE_BAD;
	if(!join_path_checked(e->path,dir,p)) return PARSE_PATH_TOO_LONG;
	while(*p && !is_space(*p)) p++;
	skip_ws(&p);
	if(*p && *p!='#'){
		u32 crc;
		if(!parse_hex_u32(&p,&crc)) return PARSE_BAD;
		e->crc32=crc;
		e->has_crc=1;
	}
	skip_ws(&p);
	if(*p && *p!='#'){
		u32 size;
		if(!parse_dec_u32(&p,&size)) return PARSE_BAD;
		e->size=size;
		e->has_size=1;
	}
	if(!trailing_ok(p)) return PARSE_BAD;
	return PARSE_OK;
}

EspMapLoadStatus EspLoadMapEx(const char* dir,EspFlashMap* map,const EspFlashLayout* layout,EspMapLoadReport* report){
	char mapPath[ESP_PATH_MAX];
	u8 lineLen=0;
	u8 lineTooLong=0;
	u8 c;
	u16 got;
	u16 lineNo=1;
	map->count=0;
	g_layout=layout;
	if(report){
		report->status=ESP_MAP_LOAD_OK;
		report->line=0;
	}
	{
		char map_name[8];
		strcpy_P(map_name,PSTR("MAP.TXT"));
		if(!join_path_checked(mapPath,dir,map_name)){
			if(report){ report->status=ESP_MAP_LOAD_PATH_TOO_LONG; report->line=0; }
			return ESP_MAP_LOAD_PATH_TOO_LONG;
		}
	}
	if(!EspSdOpen(mapPath)){
		if(report){ report->status=ESP_MAP_LOAD_NO_MAP; report->line=0; }
		return ESP_MAP_LOAD_NO_MAP;
	}
	while(1){
		got=EspSdRead(&c,1);
		if(got==1 && c!='\n'){
			if(lineLen<sizeof(g_mapLine)-1) g_mapLine[lineLen++]=(char)c;
			else lineTooLong=1;
			continue;
		}
		g_mapLine[lineLen]=0;
		if(lineTooLong){
			if(report){ report->status=ESP_MAP_LOAD_LINE_TOO_LONG; report->line=lineNo; }
			return ESP_MAP_LOAD_LINE_TOO_LONG;
		}
		if(lineLen){
			EspMapEntry tmp;
			ParseLineResult pr=parse_line(dir,g_mapLine,&tmp);
			if(pr==PARSE_OK){
				if(map->count>=ESP_MAP_MAX_FILES){
					if(report){ report->status=ESP_MAP_LOAD_TOO_MANY; report->line=lineNo; }
					return ESP_MAP_LOAD_TOO_MANY;
				}
				map->e[map->count++]=tmp;
			}else if(pr==PARSE_BAD){
				if(report){ report->status=ESP_MAP_LOAD_BAD_LINE; report->line=lineNo; }
				return ESP_MAP_LOAD_BAD_LINE;
			}else if(pr==PARSE_PATH_TOO_LONG){
				if(report){ report->status=ESP_MAP_LOAD_PATH_TOO_LONG; report->line=lineNo; }
				return ESP_MAP_LOAD_PATH_TOO_LONG;
			}
		}
		lineLen=0;
		lineTooLong=0;
		if(got!=1) break;
		lineNo++;
	}
	return ESP_MAP_LOAD_OK;
}

u8 EspLoadMap(const char* dir,EspFlashMap* map,const EspFlashLayout* layout){
	return EspLoadMapEx(dir,map,layout,0)==ESP_MAP_LOAD_OK;
}

#include "esp_at_escape.h"

u8 EspAtEscape(char* out,u8 out_size,const char* in){
	u8 n=0;
	while(*in){
		u8 c=(u8)*in++;
		if(c<32 || c>126)
			return 0;
		if(c=='"' || c=='\\'){
			if(n+2>=out_size)
				return 0;
			out[n++]='\\';
			out[n++]=(char)c;
		}else{
			if(n+1>=out_size)
				return 0;
			out[n++]=(char)c;
		}
	}
	out[n]=0;
	return 1;
}

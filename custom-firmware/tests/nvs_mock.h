/* The real un_net.inc profile adapter runs against this namespace-limited
 * NVS model. Commit failure must leave the persisted value unchanged. */
typedef int esp_err_t;
typedef unsigned nvs_handle;
#define NVS_READONLY 0
#define NVS_READWRITE 1
#define ESP_ERR_NVS_NOT_FOUND 2
static unsigned nvs_opened,nvs_writes,nvs_fail;
static uint8_t nvs_names[4][24],nvs_lengths[4],nvs_present;
static uint8_t nvs_staged[24],nvs_size,nvs_slot;
static int nvs_open(const char *name,unsigned mode,nvs_handle *handle){
    assert(!strcmp(name,"uzenet") && mode<=1);*handle=1;nvs_opened++;return 0;
}
static void nvs_close(nvs_handle handle){assert(handle==1 && nvs_opened);nvs_opened--;}
static unsigned nvs_key(const char *key){assert(!strncmp(key,"player",6) && key[6]>='0' && key[6]<='3' && !key[7]);return key[6]-'0';}
static int nvs_get_blob(nvs_handle handle,const char *key,void *out,size_t *size){
    assert(handle==1);unsigned slot=nvs_key(key);
    if(!(nvs_present&(1u<<slot)))return ESP_ERR_NVS_NOT_FOUND;
    assert(*size>=nvs_lengths[slot]);*size=nvs_lengths[slot];memcpy(out,nvs_names[slot],*size);return 0;
}
static int nvs_set_blob(nvs_handle handle,const char *key,const void *in,size_t size){
    assert(handle==1 && size<=24);nvs_slot=nvs_key(key);nvs_size=size;memcpy(nvs_staged,in,size);return 0;
}
static int nvs_commit(nvs_handle handle){
    assert(handle==1);if(nvs_fail)return -1;
    nvs_writes++;nvs_present|=1u<<nvs_slot;nvs_lengths[nvs_slot]=nvs_size;
    memcpy(nvs_names[nvs_slot],nvs_staged,nvs_size);return 0;
}

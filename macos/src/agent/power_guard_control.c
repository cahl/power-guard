#include <xpc/xpc.h>
#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define SERVICE "cloud.eth0.powerguard.control"
static bool parse_bool(const char *s,bool *v){if(!strcmp(s,"0")){*v=false;return true;}if(!strcmp(s,"1")){*v=true;return true;}return false;}
static bool parse_grace(const char *s,int64_t *v){char *e=NULL;errno=0;long long n=strtoll(s,&e,10);if(errno||e==s||*e||n<0||n>3600)return false;*v=(int64_t)n;return true;}
static void usage(const char *p){fprintf(stderr,"Usage: %s status | logs | set <power:0|1> <lid:0|1> <grace:0-3600> <usb-port:0-64>\n",p);}
int main(int argc,char **argv){
 if(argc<2){usage(argv[0]);return 1;} xpc_object_t req=xpc_dictionary_create(NULL,NULL,0);
 if(!strcmp(argv[1],"status")&&argc==2)xpc_dictionary_set_string(req,"command","status");
 else if(!strcmp(argv[1],"logs")&&argc==2)xpc_dictionary_set_string(req,"command","logs");
 else if(!strcmp(argv[1],"set")&&argc==6){bool p=false,l=false;int64_t g=0;
  bool settings_valid=parse_bool(argv[2],&p)&&parse_bool(argv[3],&l)&&parse_grace(argv[4],&g);
  char *e=NULL;errno=0;long port=strtol(argv[5],&e,10);
  bool port_valid=!errno&&e!=argv[5]&&*e=='\0'&&port>=0&&port<=64;
  if(!settings_valid||!port_valid){usage(argv[0]);xpc_release(req);return 1;}
  xpc_dictionary_set_string(req,"command","set_config");xpc_dictionary_set_bool(req,"power_enabled",p);xpc_dictionary_set_bool(req,"lid_enabled",l);xpc_dictionary_set_int64(req,"grace_seconds",g);xpc_dictionary_set_int64(req,"usb_port_selection",port);
 }else{usage(argv[0]);xpc_release(req);return 1;}
 xpc_connection_t c=xpc_connection_create_mach_service(SERVICE,NULL,XPC_CONNECTION_MACH_SERVICE_PRIVILEGED);
 if(!c){fprintf(stderr,"Power Guard XPC service unavailable.\n");xpc_release(req);return 1;}
 xpc_connection_set_event_handler(c, ^(xpc_object_t event) {
  if (event == XPC_ERROR_CONNECTION_INVALID) {
   /* Expected: the synchronous request has completed and this client cancels
      its one-shot connection before exiting. */
   return;
  }
  if (xpc_get_type(event) == XPC_TYPE_ERROR) {
   const char *description = xpc_dictionary_get_string(event, XPC_ERROR_KEY_DESCRIPTION);
   fprintf(stderr, "Power Guard XPC connection error: %s\n",
           description ? description : "unknown");
  }
 });
 xpc_connection_activate(c);
 xpc_object_t r=xpc_connection_send_message_with_reply_sync(c,req);
 xpc_connection_cancel(c);xpc_release(c);xpc_release(req);
 if(!r||xpc_get_type(r)==XPC_TYPE_ERROR){if(r)xpc_release(r);fprintf(stderr,"No response from Power Guard service.\n");return 1;}
 if(!xpc_dictionary_get_bool(r,"ok")){const char *e=xpc_dictionary_get_string(r,"error");fprintf(stderr,"Power Guard request rejected: %s\n",e?e:"unknown");xpc_release(r);return 1;}
 if(!strcmp(argv[1],"logs")){
  const char *logs=xpc_dictionary_get_string(r,"logs");
  if(logs&&*logs)fputs(logs,stdout);
 }else if(!strcmp(argv[1],"status")){const char *s=xpc_dictionary_get_string(r,"power_source");
  printf("{\"ok\":true,\"power_enabled\":%s,\"lid_enabled\":%s,\"power_armed\":%s,\"lid_armed\":%s,\"grace_seconds\":%" PRId64 ",\"grace_remaining_seconds\":%" PRId64 ",\"usb_port_selection\":%" PRId64 ",\"usb_port_count\":%" PRId64 ",\"usb_port_names\":[",
   xpc_dictionary_get_bool(r,"power_enabled")?"true":"false",xpc_dictionary_get_bool(r,"lid_enabled")?"true":"false",
   xpc_dictionary_get_bool(r,"power_armed")?"true":"false",xpc_dictionary_get_bool(r,"lid_armed")?"true":"false",
   xpc_dictionary_get_int64(r,"grace_seconds"),xpc_dictionary_get_int64(r,"grace_remaining_seconds"),xpc_dictionary_get_int64(r,"usb_port_selection"),xpc_dictionary_get_int64(r,"usb_port_count"));
  xpc_object_t names=xpc_dictionary_get_value(r,"usb_port_names");
  if(names&&xpc_get_type(names)==XPC_TYPE_ARRAY){
   for(size_t i=0;i<xpc_array_get_count(names);i++){
    const char *label=xpc_array_get_string(names,i);
    if(label)printf("%s\"%s\"",i?",":"",label);
   }
  }
  printf("],\"power_source\":\"%s\"}\n",s?s:"Unavailable");
 }else puts("{\"ok\":true}");
 xpc_release(r);return 0;
}

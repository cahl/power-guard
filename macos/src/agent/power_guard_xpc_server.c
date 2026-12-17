#include <CoreFoundation/CoreFoundation.h>
#include "power_guard_usb_ports.h"
#include <IOKit/ps/IOPowerSources.h>
#include <SystemConfiguration/SystemConfiguration.h>
#include <xpc/xpc.h>
#include <dispatch/dispatch.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include "power_guard_logging.h"
#include <unistd.h>
#include <sys/wait.h>
#define POWER_GUARD_PREF_DOMAIN CFSTR("cloud.eth0.powerguard")
#define SERVICE "cloud.eth0.powerguard.control"
extern int64_t power_guard_grace_remaining(void);
extern bool power_guard_power_armed(void);
extern bool power_guard_lid_armed(void);
static bool read_bool(CFStringRef key) {
 CFPropertyListRef v=CFPreferencesCopyValue(key,POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);
 bool b=false; if(v&&CFGetTypeID(v)==CFBooleanGetTypeID())b=CFBooleanGetValue((CFBooleanRef)v);
 if(v)CFRelease(v); return b;
}
static int64_t read_usb_port(void) {
 CFPropertyListRef v=CFPreferencesCopyValue(CFSTR("USBPortSelection"),POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);
 long n=0; if(v&&CFGetTypeID(v)==CFNumberGetTypeID())CFNumberGetValue((CFNumberRef)v,kCFNumberLongType,&n);
 if(v)CFRelease(v); if(n<0||n>64)n=0; return (int64_t)n;
}
static int64_t read_grace(void) {
 CFPropertyListRef v=CFPreferencesCopyValue(CFSTR("GracePeriodSeconds"),POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);
 long n=15; if(v&&CFGetTypeID(v)==CFNumberGetTypeID())CFNumberGetValue((CFNumberRef)v,kCFNumberLongType,&n);
 if(v)CFRelease(v); if(n<0)n=0; if(n>3600)n=3600; return (int64_t)n;
}
static const char *source_name(void) {
 CFTypeRef info=IOPSCopyPowerSourcesInfo(); if(!info)return "Unavailable";
 CFStringRef s=IOPSGetProvidingPowerSourceType(info); const char *n="Unavailable";
 if(s&&CFGetTypeID(s)==CFStringGetTypeID()){
  if(CFStringCompare(s,CFSTR(kIOPMACPowerKey),0)==kCFCompareEqualTo)n="AC Power";
  else if(CFStringCompare(s,CFSTR(kIOPMBatteryPowerKey),0)==kCFCompareEqualTo)n="Battery Power";
  else if(CFStringCompare(s,CFSTR(kIOPMUPSPowerKey),0)==kCFCompareEqualTo)n="UPS Power";
 }
 CFRelease(info); return n;
}
static bool authorized(xpc_connection_t peer) {
 uid_t uid=0; CFStringRef name=SCDynamicStoreCopyConsoleUser(NULL,&uid,NULL);
 if(!name)return false; CFRelease(name);
 return uid!=0&&xpc_connection_get_euid(peer)==uid;
}
static void error_reply(xpc_connection_t peer,xpc_object_t req,const char *error) {
 xpc_object_t r=xpc_dictionary_create_reply(req); if(!r)return;
 xpc_dictionary_set_bool(r,"ok",false); xpc_dictionary_set_string(r,"error",error);
 xpc_connection_send_message(peer,r); xpc_release(r);
}
static void handle(xpc_connection_t peer,xpc_object_t req) {
 if(!authorized(peer)){error_reply(peer,req,"not_authorized");power_guard_log(LOG_WARNING,"Rejected control request from uid %u.",(unsigned)xpc_connection_get_euid(peer));return;}
 const char *cmd=xpc_dictionary_get_string(req,"command");
 if(!cmd){error_reply(peer,req,"missing_command");return;}
 if(strcmp(cmd,"logs")==0){
  /* Keep the log utility's diagnostic output visible, but do not report a
     failed log query as a successful empty result. */
  const char *command = "/usr/bin/log show --style compact --last 7d --info --predicate 'subsystem == \"com.powerguard.agent\"' 2>&1";
  FILE *stream = popen(command, "r");
  if (!stream) { error_reply(peer, req, "could_not_start_log_reader"); return; }
  size_t length = 0;
  const size_t maximum = 262144;
  char *buffer = calloc(maximum + 1, 1);
  if (!buffer) { (void)pclose(stream); error_reply(peer, req, "log_buffer_allocation_failed"); return; }
  char chunk[4096];
  while (fgets(chunk, sizeof(chunk), stream) != NULL) {
   if (length >= maximum) continue;
   size_t chunk_length = strlen(chunk);
   if (chunk_length > maximum - length) chunk_length = maximum - length;
   memcpy(buffer + length, chunk, chunk_length);
   length += chunk_length;
   buffer[length] = '\0';
  }
  int status = pclose(stream);
  if (status == -1 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
   char error[512];
   (void)snprintf(error, sizeof(error), "log_show_failed: %.470s",
                  buffer[0] ? buffer : "log utility exited unsuccessfully");
   free(buffer);
   error_reply(peer, req, error);
   return;
  }
  xpc_object_t r = xpc_dictionary_create_reply(req);
  if (r) {
   xpc_dictionary_set_bool(r, "ok", true);
   xpc_dictionary_set_string(r, "logs", buffer);
   xpc_connection_send_message(peer, r); xpc_release(r);
  }
  free(buffer);
  return;
 }
 if(strcmp(cmd,"status")==0){
  xpc_object_t r=xpc_dictionary_create_reply(req);if(!r)return;
  xpc_dictionary_set_bool(r,"ok",true);
  xpc_dictionary_set_bool(r,"power_enabled",read_bool(CFSTR("PowerProtectionEnabled")));
  xpc_dictionary_set_bool(r,"lid_enabled",read_bool(CFSTR("LidProtectionEnabled")));
  xpc_dictionary_set_bool(r,"power_armed",power_guard_power_armed());
  xpc_dictionary_set_bool(r,"lid_armed",power_guard_lid_armed());
  xpc_dictionary_set_int64(r,"grace_seconds",read_grace());
  xpc_dictionary_set_int64(r,"grace_remaining_seconds",power_guard_grace_remaining());
  xpc_dictionary_set_int64(r,"usb_port_selection",read_usb_port());
  int connector_count=power_guard_usb_port_count();
  xpc_object_t connector_names=xpc_array_create(NULL,0);
  if(connector_count>0){
   for(int i=1;i<=connector_count;i++){
    char label[64];
    if(power_guard_usb_port_label(i,label,sizeof(label))!=0){
     connector_count=-1;
     xpc_release(connector_names);
     connector_names=xpc_array_create(NULL,0);
     break;
    }
    xpc_object_t connector_name=xpc_string_create(label);
    if(connector_name==NULL){
     connector_count=-1;
     xpc_release(connector_names);
     connector_names=xpc_array_create(NULL,0);
     break;
    }
    xpc_array_append_value(connector_names,connector_name);
    xpc_release(connector_name);
   }
  }
  xpc_dictionary_set_int64(r,"usb_port_count",connector_count);
  xpc_dictionary_set_value(r,"usb_port_names",connector_names);
  xpc_release(connector_names);
  xpc_dictionary_set_string(r,"power_source",source_name());
  xpc_connection_send_message(peer,r);xpc_release(r);return;
 }
 if(strcmp(cmd,"set_config")!=0){error_reply(peer,req,"unknown_command");return;}
 xpc_object_t p=xpc_dictionary_get_value(req,"power_enabled"),l=xpc_dictionary_get_value(req,"lid_enabled"),g=xpc_dictionary_get_value(req,"grace_seconds"),u=xpc_dictionary_get_value(req,"usb_port_selection");
 if(!p||xpc_get_type(p)!=XPC_TYPE_BOOL||!l||xpc_get_type(l)!=XPC_TYPE_BOOL||!g||xpc_get_type(g)!=XPC_TYPE_INT64||!u||xpc_get_type(u)!=XPC_TYPE_INT64){error_reply(peer,req,"invalid_settings");return;}
 int64_t seconds=xpc_dictionary_get_int64(req,"grace_seconds");
 int64_t port=xpc_dictionary_get_int64(req,"usb_port_selection");
 int available_ports=power_guard_usb_port_count();
 if(port<0||port>64||(port>0&&(available_ports<0||port>available_ports))){error_reply(peer,req,"invalid_usb_port_selection_or_unavailable_controller");return;}
 if(seconds<0||seconds>3600){error_reply(peer,req,"grace_out_of_range");return;}
 int n=(int)seconds; CFNumberRef number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&n);
 if(!number){error_reply(peer,req,"allocation_failed");return;}
 CFPreferencesSetValue(CFSTR("PowerProtectionEnabled"),xpc_dictionary_get_bool(req,"power_enabled")?kCFBooleanTrue:kCFBooleanFalse,POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);
 CFPreferencesSetValue(CFSTR("LidProtectionEnabled"),xpc_dictionary_get_bool(req,"lid_enabled")?kCFBooleanTrue:kCFBooleanFalse,POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);
 CFPreferencesSetValue(CFSTR("GracePeriodSeconds"),number,POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);CFRelease(number);
 int port_value=(int)port; CFNumberRef port_number=CFNumberCreate(kCFAllocatorDefault,kCFNumberIntType,&port_value);
 if(!port_number){error_reply(peer,req,"allocation_failed");return;}
 CFPreferencesSetValue(CFSTR("USBPortSelection"),port_number,POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost);CFRelease(port_number);
 if(!CFPreferencesSynchronize(POWER_GUARD_PREF_DOMAIN,kCFPreferencesAnyUser,kCFPreferencesAnyHost)){error_reply(peer,req,"preferences_write_failed");return;}
 (void)kill(getpid(),SIGHUP);
 xpc_object_t r=xpc_dictionary_create_reply(req);if(r){xpc_dictionary_set_bool(r,"ok",true);xpc_connection_send_message(peer,r);xpc_release(r);}
 power_guard_log(LOG_NOTICE,"Configuration updated through console-user XPC interface.");
}
void power_guard_xpc_start(void) {
 xpc_connection_t listener=xpc_connection_create_mach_service(SERVICE,dispatch_get_main_queue(),XPC_CONNECTION_MACH_SERVICE_LISTENER);
 if(!listener){power_guard_log(LOG_ERR,"Could not create XPC control listener; GUI settings unavailable.");return;}
 xpc_connection_set_event_handler(listener,^(xpc_object_t event){
  if(xpc_get_type(event)!=XPC_TYPE_CONNECTION)return;
  xpc_connection_t peer=(xpc_connection_t)event;
  xpc_connection_set_target_queue(peer,dispatch_get_main_queue());
  xpc_connection_set_event_handler(peer,^(xpc_object_t message){if(xpc_get_type(message)==XPC_TYPE_DICTIONARY)handle(peer,message);});
  xpc_connection_resume(peer);
 });
 xpc_connection_resume(listener);power_guard_log(LOG_NOTICE,"Authenticated Power Guard XPC settings service ready.");
}

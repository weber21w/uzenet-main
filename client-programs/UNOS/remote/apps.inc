/* Shared Remote menu registry: client app id, HELLO request, menu label.
 * Add entries here as new server backends become available. */
UOS_REMOTE_APP(1,UOS_REQ_GEOS128_HELLO,"GEOS")
UOS_REMOTE_APP(0,UOS_REQ_STREAM_HELLO,"SymbOS")
UOS_REMOTE_APP(3,UOS_REQ_LYNX_HELLO,"Lynx")
/* Radio is a local app controlling the existing tunnel-1 native server. */
UOS_REMOTE_APP(4,0,"Radio")

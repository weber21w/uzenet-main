; ----------------------------------------------------------------------
	.export	kt_shio, kt_shio_end
kt_shio:
	.byte	"SHIO"
kt_shio_end:
; ----------------------------------
	.export	kt_dev_name, kt_dev_name_end
kt_dev_name:
	.res	4, 0
kt_dev_name_end:

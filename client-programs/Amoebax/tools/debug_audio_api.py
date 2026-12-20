"""Send explicit debugging commands to a local CUzeBox API instance."""
import sys, json, socket
port=int(sys.argv[1])
with socket.create_connection(('127.0.0.1',port),timeout=10) as s:
    stream=s.makefile('rwb')
    print(stream.readline().decode().strip())
    for command in sys.argv[2:]:
        stream.write((command+'\n').encode()); stream.flush()
        print(command, stream.readline().decode().strip())

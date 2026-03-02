#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define PORT 9090
#define BUFFER_SIZE 1024

void sendHtml( int sock, const char* file )
{
	FILE* html = fopen( file, "rb" );
	if ( !html ) {
		perror( "Could not open Html file" );
		return;	// STOP here
	}

	// Get file size
	fseek( html, 0, SEEK_END );
	long file_size = ftell( html );
	rewind( html );

	// Build proper HTTP header
	char header[ 256 ];
	snprintf( header, sizeof( header ),
				 "HTTP/1.1 200 OK\r\n"
				 "Content-Type: text/html\r\n"
				 "Content-Length: %ld\r\n"
				 "Connection: close\r\n"
				 "\r\n",
				 file_size );

	send( sock, header, strlen( header ), 0 );
	char buffer[ BUFFER_SIZE ];
	size_t bytes_read = 0;

	while ( ( bytes_read = fread( buffer, 1, BUFFER_SIZE, html ) ) > 0 ) {
		send( sock, buffer, bytes_read, 0 );
	}

	fclose( html );
}

int main()
{
	int serverSocket = socket( AF_INET, SOCK_STREAM, 0 );
	// AF_INET is ipv4 and SOCK_STREAM is for TCP,
	// SOCK_DGRAM is for UDP
	if ( serverSocket < 0 ) {
		perror( "Could not get Server Socket file descriptor" );
		return -1;
	}
	// Allow quick restart
	int opt = 1;
	setsockopt( serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof( opt ) );

	struct sockaddr_in serverAddr = { 0 };
	serverAddr.sin_family = AF_INET;							// ipv4
	serverAddr.sin_addr.s_addr = htonl( INADDR_ANY );	// set it to any address; only one
																		// bcs we're doing localhost only
	serverAddr.sin_port = htons( PORT );

	if ( bind( serverSocket, (struct sockaddr*)&serverAddr, sizeof( serverAddr ) ) < 0 ) {
		perror( "Could not bind to server socket and address" );
		return -1;
	}

	if ( listen( serverSocket, 5 ) < 0 ) {
		perror( "Could not listen on server socket and ip" );
		return -1;
	}
	printf( "listening on port %d\n", PORT );

	while ( 1 ) {
		struct sockaddr_in clientAddr;
		socklen_t clientLen = sizeof( clientAddr );
		int clientSocket = accept( serverSocket, (struct sockaddr*)&clientAddr, &clientLen );

		if ( clientSocket < 0 ) {
			perror( "Could not accept client" );
			continue;
		}
		puts( "Client connected\n" );

		// Read request (IMPORTANT)
		char requestbuf[ BUFFER_SIZE ] = { 0 };
		recv( clientSocket, requestbuf, BUFFER_SIZE, 0 );
		// print the browser request info
		printf( "%s\n", requestbuf );

		sendHtml( clientSocket, "./static/home.html" );

		puts( "Client disconnected\n" );
		close( clientSocket );
	}
	close( serverSocket );

	return 0;
}

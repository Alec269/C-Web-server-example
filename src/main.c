#include <arpa/inet.h>	// sockaddr_in, htonl, htons
#include <signal.h>
#include <stdio.h>  // printf, perror
#include <stdlib.h>
#include <string.h>		 // strcmp, strtok
#include <sys/socket.h>	 // socket, bind, listen, accept
#include <unistd.h>		 // close

#define PORT 9090
#define BUFFER_SIZE 1024

/*
 * Maps a URL route to a file path.
 * Example:
 *   GET /home  -> static/home.html
 *   GET /about -> static/about.html
 */
char* parseRoute( const char* route )
{
	if ( strcmp( route, "home" ) == 0 ) {
		return "static/home.html";
	} else if ( strcmp( route, "about" ) == 0 ) {
		return "static/about.html";
	} else if ( strcmp( route, "favicon.ico" ) == 0 ) {
		return "static/favicon.ico";
	}

	// Default fallback (404-style page)
	return "static/notFound.html";
}

/*
 * Sends an HTTP response with file contents.
 * Assumes file exists and is readable.
 */
void sendHtml( int sock, const char* file )
{
	FILE* html = fopen( file, "rb" );
	if ( !html ) {
		perror( "Could not open HTML file" );
		return;
	}

	// Determine file size
	fseek( html, 0, SEEK_END );
	long file_size = ftell( html );
	rewind( html );

	// Build HTTP header
	char header[ 256 ];
	snprintf( header, sizeof( header ),
				 "HTTP/1.1 200 OK\r\n"
				 "Content-Type: text/html\r\n"
				 "Content-Length: %ld\r\n"
				 "Connection: close\r\n"
				 "\r\n",
				 file_size );

	// Send header first
	send( sock, header, strlen( header ), 0 );

	// Send file in chunks
	char buffer[ BUFFER_SIZE ];
	size_t bytes_read;

	while ( ( bytes_read = fread( buffer, 1, BUFFER_SIZE, html ) ) > 0 ) {
		send( sock, buffer, bytes_read, 0 );
	}

	fclose( html );
}

void handle_sigint( int sig )
{
	printf( "\nShutting down server...\n" );
	exit( 0 );
}

int main()
{
	signal( SIGINT, handle_sigint );
	signal( SIGTERM, handle_sigint );
	// Create TCP socket (IPv4)
	int serverSocket = socket( AF_INET, SOCK_STREAM, 0 );
	if ( serverSocket < 0 ) {
		perror( "Socket creation failed" );
		return -1;
	}

	// Allow quick restart of server
	int opt = 1;
	setsockopt( serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof( opt ) );

	// Configure server address
	struct sockaddr_in serverAddr = { 0 };
	serverAddr.sin_family = AF_INET;							// IPv4
	serverAddr.sin_addr.s_addr = htonl( INADDR_ANY );	// Listen on all interfaces
	serverAddr.sin_port = htons( PORT );					// Port 9090

	// Bind socket to address and port
	if ( bind( serverSocket, (struct sockaddr*)&serverAddr, sizeof( serverAddr ) ) < 0 ) {
		perror( "Bind failed" );
		return -1;
	}

	// Begin listening for connections
	if ( listen( serverSocket, 5 ) < 0 ) {
		perror( "Listen failed" );
		return -1;
	}

	printf( "Listening on port %d\n", PORT );

	// Main server loop
	while ( 1 ) {

		struct sockaddr_in clientAddr;
		socklen_t clientLen = sizeof( clientAddr );

		// Accept incoming client
		int clientSocket = accept( serverSocket, (struct sockaddr*)&clientAddr, &clientLen );

		if ( clientSocket < 0 ) {
			perror( "Accept failed" );
			continue;
		}

		printf( "Client connected\n" );

		// Read HTTP request
		char requestbuf[ BUFFER_SIZE ] = { 0 };
		recv( clientSocket, requestbuf, BUFFER_SIZE - 1, 0 );

		// Print raw request (for debugging)
		printf( "%s\n", requestbuf );

		/*
		 * Basic parsing:
		 * Request format:
		 *   GET /route HTTP/1.1
		 *
		 * Skip "GET /" (5 chars) and extract route
		 */
		char* token = requestbuf + 5;
		char* route = strtok( token, " " );

		// Send matching file
		sendHtml( clientSocket, parseRoute( route ) );

		printf( "Client disconnected\n" );

		close( clientSocket );
	}

	close( serverSocket );
	return 0;
}

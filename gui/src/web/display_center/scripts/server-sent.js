
if(typeof(EventSource) !== "undefined") {
	var source = new EventSource("scripts/lamss_display_updater.php");

	source.onmessage = function(event) {
		// console.log("message received!");
		console.log("RECEIVED: " +event.data);

		if (event.data.substr(0,4) === "img:") {
			var img_stats = JSON.parse(event.data.substr(4));
			var image = document.querySelector('#' + img_stats.id + ' img');
			image.src = img_stats.src + "?" + img_stats.time;

		} else if (event.data.substr(0,5) === "json:") {
			try { var json_in = JSON.parse(event.data.substr(5)); }
			catch (err) {console.log("error parsing JSON");}

			if (json_in.hasOwnProperty('eofs')) {
				var vals = json_in['eofs'];

				// Disable
				for (ii = 1; ii < 9; ii++) {
					eof = "eof"+ii;
					document.getElementById(eof).innerHTML = "--";
					document.getElementById(eof).className = document.getElementById(eof).className.replace("active","");
				}

				for (var eof in vals) {
					console.log(vals[eof]);
					document.getElementById(eof).innerHTML = vals[eof];
					document.getElementById(eof).className = "active";
				}
			}

			// console.log(json_in);

		} else if (event.data.substr(0,4) === "dbm:") {
			document.getElementById("debug-in").innerHTML += "Debug Msg:   " + event.data.substr(4) + "<br>";
		} else if (event.data.substr(0,4) === "msg:") {
			document.getElementById("debug-in").innerHTML += "Msg:   " + event.data.substr(4) + "<br>";
		} else if (event.data.substr(0,4) === "log:") {
			console.log(event.data.substr(4));
		} else {
			document.getElementById("debug-in").innerHTML += "unknown : "+ event.data + "<br>";
		}
	};
} else {
	document.getElementById("result").innerHTML = "Sorry, your browser does not support server-sent events...";
}
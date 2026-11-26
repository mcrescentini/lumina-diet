export namespace config {
	
	export class Output {
	    mode: string;
	    folder?: string;
	    suffix?: string;
	    keepStructure: boolean;
	    conflict: number;
	    heicOriginal: string;
	    jpegExt: string;
	
	    static createFrom(source: any = {}) {
	        return new Output(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.mode = source["mode"];
	        this.folder = source["folder"];
	        this.suffix = source["suffix"];
	        this.keepStructure = source["keepStructure"];
	        this.conflict = source["conflict"];
	        this.heicOriginal = source["heicOriginal"];
	        this.jpegExt = source["jpegExt"];
	    }
	}
	export class Automation {
	    id: string;
	    name: string;
	    folder: string;
	    recursive: boolean;
	    enabled: boolean;
	    photos: boolean;
	    heic: boolean;
	    videos: boolean;
	    options: engine.Options;
	    output: Output;
	    // Go type: time
	    created: any;
	
	    static createFrom(source: any = {}) {
	        return new Automation(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.id = source["id"];
	        this.name = source["name"];
	        this.folder = source["folder"];
	        this.recursive = source["recursive"];
	        this.enabled = source["enabled"];
	        this.photos = source["photos"];
	        this.heic = source["heic"];
	        this.videos = source["videos"];
	        this.options = this.convertValues(source["options"], engine.Options);
	        this.output = this.convertValues(source["output"], Output);
	        this.created = this.convertValues(source["created"], null);
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}
	
	export class Settings {
	    version: number;
	    options: engine.Options;
	    output: Output;
	    recursive: boolean;
	    workers: number;
	    notifications: boolean;
	    sound: boolean;
	    language: string;
	    theme: string;
	    videoEnabled: boolean;
	    automations: Automation[];
	
	    static createFrom(source: any = {}) {
	        return new Settings(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.version = source["version"];
	        this.options = this.convertValues(source["options"], engine.Options);
	        this.output = this.convertValues(source["output"], Output);
	        this.recursive = source["recursive"];
	        this.workers = source["workers"];
	        this.notifications = source["notifications"];
	        this.sound = source["sound"];
	        this.language = source["language"];
	        this.theme = source["theme"];
	        this.videoEnabled = source["videoEnabled"];
	        this.automations = this.convertValues(source["automations"], Automation);
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}

}

export namespace engine {
	
	export class Options {
	    level: number;
	    progressive: number;
	    metadata: number;
	    resizeMode: number;
	    resizeA: number;
	    resizeB: number;
	    color: number;
	    skipLowQuality: boolean;
	    force: boolean;
	    allowSecondary: boolean;
	    minSaving: number;
	
	    static createFrom(source: any = {}) {
	        return new Options(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.level = source["level"];
	        this.progressive = source["progressive"];
	        this.metadata = source["metadata"];
	        this.resizeMode = source["resizeMode"];
	        this.resizeA = source["resizeA"];
	        this.resizeB = source["resizeB"];
	        this.color = source["color"];
	        this.skipLowQuality = source["skipLowQuality"];
	        this.force = source["force"];
	        this.allowSecondary = source["allowSecondary"];
	        this.minSaving = source["minSaving"];
	    }
	}

}

export namespace ipc {
	
	export class AutoStatus {
	    id: string;
	    name: string;
	    active: boolean;
	    busy: boolean;
	    lastError?: string;
	    lastFile?: string;
	    // Go type: time
	    lastRun?: any;
	    saved: number;
	    files: number;
	
	    static createFrom(source: any = {}) {
	        return new AutoStatus(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.id = source["id"];
	        this.name = source["name"];
	        this.active = source["active"];
	        this.busy = source["busy"];
	        this.lastError = source["lastError"];
	        this.lastFile = source["lastFile"];
	        this.lastRun = this.convertValues(source["lastRun"], null);
	        this.saved = source["saved"];
	        this.files = source["files"];
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}
	export class Status {
	    version: string;
	    paused: boolean;
	    automations: AutoStatus[];
	    totals: store.Stats;
	    videoReady: boolean;
	    videoError?: string;
	
	    static createFrom(source: any = {}) {
	        return new Status(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.version = source["version"];
	        this.paused = source["paused"];
	        this.automations = this.convertValues(source["automations"], AutoStatus);
	        this.totals = this.convertValues(source["totals"], store.Stats);
	        this.videoReady = source["videoReady"];
	        this.videoError = source["videoError"];
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}

}

export namespace main {
	
	export class AgentView {
	    installed: boolean;
	    running: boolean;
	    status?: ipc.Status;
	    error?: string;
	
	    static createFrom(source: any = {}) {
	        return new AgentView(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.installed = source["installed"];
	        this.running = source["running"];
	        this.status = this.convertValues(source["status"], ipc.Status);
	        this.error = source["error"];
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}
	export class BatchRequest {
	    paths: string[];
	    mode: string;
	    output?: config.Output;
	
	    static createFrom(source: any = {}) {
	        return new BatchRequest(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.paths = source["paths"];
	        this.mode = source["mode"];
	        this.output = this.convertValues(source["output"], config.Output);
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}
	export class InfoView {
	    version: string;
	    engine: string;
	    os: string;
	    videoReady: boolean;
	    videoError: string;
	    encoder: string;
	    configDir: string;
	
	    static createFrom(source: any = {}) {
	        return new InfoView(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.version = source["version"];
	        this.engine = source["engine"];
	        this.os = source["os"];
	        this.videoReady = source["videoReady"];
	        this.videoError = source["videoError"];
	        this.encoder = source["encoder"];
	        this.configDir = source["configDir"];
	    }
	}
	export class StatsView {
	    app: store.Stats;
	    agent: store.Stats;
	    today: store.Stats;
	
	    static createFrom(source: any = {}) {
	        return new StatsView(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.app = this.convertValues(source["app"], store.Stats);
	        this.agent = this.convertValues(source["agent"], store.Stats);
	        this.today = this.convertValues(source["today"], store.Stats);
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}

}

export namespace store {
	
	export class LogEntry {
	    // Go type: time
	    time: any;
	    source: string;
	    path: string;
	    dst?: string;
	    status: number;
	    skip: number;
	    bytesIn: number;
	    bytesOut: number;
	    message?: string;
	
	    static createFrom(source: any = {}) {
	        return new LogEntry(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.time = this.convertValues(source["time"], null);
	        this.source = source["source"];
	        this.path = source["path"];
	        this.dst = source["dst"];
	        this.status = source["status"];
	        this.skip = source["skip"];
	        this.bytesIn = source["bytesIn"];
	        this.bytesOut = source["bytesOut"];
	        this.message = source["message"];
	    }
	
		convertValues(a: any, classs: any, asMap: boolean = false): any {
		    if (!a) {
		        return a;
		    }
		    if (a.slice && a.map) {
		        return (a as any[]).map(elem => this.convertValues(elem, classs));
		    } else if ("object" === typeof a) {
		        if (asMap) {
		            for (const key of Object.keys(a)) {
		                a[key] = new classs(a[key]);
		            }
		            return a;
		        }
		        return new classs(a);
		    }
		    return a;
		}
	}
	export class Stats {
	    files: number;
	    skipped: number;
	    failed: number;
	    bytesIn: number;
	    bytesOut: number;
	
	    static createFrom(source: any = {}) {
	        return new Stats(source);
	    }
	
	    constructor(source: any = {}) {
	        if ('string' === typeof source) source = JSON.parse(source);
	        this.files = source["files"];
	        this.skipped = source["skipped"];
	        this.failed = source["failed"];
	        this.bytesIn = source["bytesIn"];
	        this.bytesOut = source["bytesOut"];
	    }
	}

}

